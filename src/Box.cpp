#include "Box.h"
#include "Render.h"

#include <QBrush>
#include <QFontMetrics>
#include <QIODevice>
#include <QPen>
#include <QPolygon>
#include <QtMath>
#include <cstring>

namespace {
const QString kCrlf = QStringLiteral("\r\n");

QString indent(int level)
{
    return QString(2 * level, QLatin1Char(' '));
}

void writeNode(QDataStream& out, const Box* box)
{
    out << box->signature();
    box->write(out);
}

Box* readNode(QDataStream& in)
{
    QString type;
    in >> type;
    if (in.status() != QDataStream::Ok)
        return nullptr;
    Box* box = Box::create(type);
    if (!box)
        return nullptr;
    if (!box->read(in) || in.status() != QDataStream::Ok) {
        delete box;
        return nullptr;
    }
    return box;
}

QColor fgColor(const Box* box)
{
    return box->isSelected() ? QColor(Qt::white) : QColor(Qt::black);
}
} // namespace

// ---------------------------------------------------------------------------
// Box
// ---------------------------------------------------------------------------
Box::Box() = default;

Box::~Box()
{
    m_parent = nullptr;
}

void Box::setCoord(int cx, int cy)
{
    setLeft(cx);
    setTop(cy);
}

void Box::setSelect(bool b)
{
    m_selected = b;
}

bool Box::isTemplate() const
{
    return m_template;
}

void Box::addBox(Box*) {}
int Box::childrenCount() const { return 0; }
Box* Box::boxAt(int) const { return nullptr; }
void Box::setBox(int, Box*) {}
void Box::insertBox(int, Box*) {}
void Box::deleteBox(int) {}
Box* Box::removeBox(int) { return nullptr; }
void Box::layout(QPainter*) {}
void Box::draw(QPainter*) {}
QString Box::className() const { return QString(); }
QString Box::toMathML(int) { return QString(); }
QString Box::toLaTeX() { return QString(); }

void Box::write(QDataStream& out) const
{
    out << m_template;
}

bool Box::read(QDataStream& in)
{
    in >> m_template;
    return in.status() == QDataStream::Ok;
}

Box* Box::create(const QString& type)
{
    if (type == QLatin1String("MI")) return new MI();
    if (type == QLatin1String("MN")) return new MN();
    if (type == QLatin1String("MO")) return new MO();
    if (type == QLatin1String("MRow")) return new MRow();
    if (type == QLatin1String("MF") || type == QLatin1String("MFrac")) return new MFrac();
    if (type == QLatin1String("MOver")) return new MOver();
    if (type == QLatin1String("MRoot")) return new MRoot();
    if (type == QLatin1String("MSubSup")) return new MSubSup();
    if (type == QLatin1String("MUnderOver") || type == QLatin1String("CMUnderOver")) return new MUnderOver();
    if (type == QLatin1String("MTable")) return new MTable();
    if (type == QLatin1String("MBrace")) return new MBrace();
    if (type == QLatin1String("MEntity")) return new Entity();
    if (type == QLatin1String("MSymbol")) return new MSymbol();
    return nullptr;
}

// ---------------------------------------------------------------------------
// CompositeBox
// ---------------------------------------------------------------------------
CompositeBox::CompositeBox() = default;

CompositeBox::~CompositeBox()
{
    for (Box* b : m_children)
        delete b;
    m_children.clear();
}

void CompositeBox::addBox(Box* box)
{
    if (!box)
        return;
    m_children.append(box);
    int n = m_children.size() - 1;
    box->setParent(this);
    box->setIndex(n);
    box->setFontSize(fontSize());
}

void CompositeBox::deleteBox(int index)
{
    if (index < 0 || index >= m_children.size())
        return;
    for (int i = index + 1; i < m_children.size(); ++i)
        m_children[i]->setIndex(i - 1);
    delete m_children[index];
    m_children.removeAt(index);
}

Box* CompositeBox::boxAt(int index) const
{
    if (index < 0 || index >= m_children.size())
        return nullptr;
    return m_children[index];
}

int CompositeBox::childrenCount() const
{
    return m_children.size();
}

void CompositeBox::insertBox(int index, Box* box)
{
    if (!box)
        return;
    if (index < 0)
        index = 0;
    for (int i = index; i < m_children.size(); ++i)
        m_children[i]->setIndex(i + 1);
    if (index > m_children.size() - 1)
        m_children.append(box);
    else
        m_children.insert(index, box);
    m_children[index]->setIndex(index);
    m_children[index]->setParent(this);
    m_children[index]->setFontSize(fontSize());
}

void CompositeBox::setBox(int index, Box* box)
{
    if (!box)
        return;
    if (index < 0)
        index = 0;
    if (index < m_children.size()) {
        delete m_children[index];
        m_children[index] = box;
    } else {
        m_children.append(box);
        index = m_children.size() - 1;
    }
    m_children[index]->setParent(this);
    m_children[index]->setIndex(index);
    m_children[index]->setFontSize(fontSize());
}

Box* CompositeBox::removeBox(int index)
{
    if (index < 0 || index >= m_children.size())
        return nullptr;
    Box* box = m_children[index];
    for (int i = index + 1; i < m_children.size(); ++i)
        m_children[i]->setIndex(i - 1);
    m_children.removeAt(index);
    return box;
}

void CompositeBox::setSelect(bool b)
{
    Box::setSelect(b);
    for (Box* c : m_children)
        c->setSelect(b);
}

bool CompositeBox::isTemplate() const
{
    for (Box* c : m_children) {
        if (!c->isTemplate())
            return false;
    }
    return true;
}

void CompositeBox::setFontSize(int n)
{
    Box::setFontSize(n);
    for (Box* c : m_children)
        c->setFontSize(n);
}

void CompositeBox::draw(QPainter* painter)
{
    for (Box* c : m_children)
        c->draw(painter);
}

void CompositeBox::layout(QPainter* painter)
{
    for (Box* c : m_children)
        c->layout(painter);
}

void CompositeBox::write(QDataStream& out) const
{
    Box::write(out);
    out << static_cast<qint32>(m_children.size());
    for (Box* c : m_children)
        writeNode(out, c);
}

bool CompositeBox::read(QDataStream& in)
{
    if (!Box::read(in))
        return false;
    qint32 n = 0;
    in >> n;
    if (n < 0 || n > 100000)
        return false;
    for (int i = 0; i < n; ++i) {
        Box* c = readNode(in);
        if (!c)
            return false;
        addBox(c);
    }
    return true;
}

// ---------------------------------------------------------------------------
// TextBox
// ---------------------------------------------------------------------------
TextBox::TextBox() = default;

void TextBox::setData(const QString& st)
{
    if (st.isEmpty())
        setTemplate(true);
    m_data = st;
}

QFont TextBox::effectiveFont() const
{
    if (isTemplate())
        return Render::makeFont(QStringLiteral("Times New Roman"), fontSize(), true, false);
    return Render::makeFont(m_fontName, fontSize(), m_italic != 0,
                            m_charSet == Render::kSymbolCharset);
}

QString TextBox::displayData() const
{
    if (isTemplate())
        return QStringLiteral("X");
    return Render::mappedText(m_data, m_charSet);
}

void TextBox::layout(QPainter*)
{
    QFont f = effectiveFont();
    QFontMetrics fm(f);
    const bool symbol = !isTemplate() && m_charSet == Render::kSymbolCharset;
    const QString fam = isTemplate() ? QStringLiteral("Times New Roman") : m_fontName;
    const bool italic = isTemplate() ? true : (m_italic != 0);
    const Render::TextMetrics tm = Render::textMetrics(fam, fontSize(), italic, symbol);
    setAscent(tm.ascent);
    const QString st = displayData();
    setWidth(fm.horizontalAdvance(st));
    setHeight(tm.height);
}

void TextBox::draw(QPainter* painter)
{
    if (!painter)
        return;
    QFont f = effectiveFont();
    QFontMetrics fm(f);
    const int x1 = left();
    const int y1 = top();
    const int x2 = x1 + width();
    const int y2 = y1 + height();
    const QColor color = fgColor(this);

    painter->save();
    painter->setFont(f);

    if (!isTemplate()) {
        QString st = m_data;
        int start = 0;
        while (start < st.size() && st.at(start).isSpace())
            ++start;
        st = st.mid(start);
        const QString disp = Render::mappedText(st, m_charSet);
        const int w = fm.horizontalAdvance(disp);
        const int x = x1 + (width() - w) / 2;
        const bool symbol = m_charSet == Render::kSymbolCharset;
        const Render::TextMetrics tm = Render::textMetrics(m_fontName, fontSize(), m_italic != 0, symbol);
        painter->setPen(color);
        painter->drawText(x, y1 + tm.ascent, disp);
    } else {
        QPen pen(QColor(0, 128, 128), 1, Qt::DotLine);
        painter->setPen(pen);
        painter->setBrush(Qt::NoBrush);
        painter->drawRect(QRect(x1, y1, x2 - x1, y2 - y1));
    }
    painter->restore();

    if (m_bInverted && !isTemplate()) {
        QFont sf = Render::makeFont(QStringLiteral("Lucida Bright Math Symbol"),
                                    fontSize(), false, true);
        QFontMetrics sfm(sf);
        const QString g = Render::symbolText(QString(QChar(0x59)));
        const int gw = sfm.horizontalAdvance(g);
        const int x = left() + (width() - gw) / 2;
        painter->save();
        painter->setFont(sf);
        painter->setPen(color);
        painter->drawText(x, top() + sfm.ascent(), g);
        painter->restore();
    }
}

void TextBox::write(QDataStream& out) const
{
    Box::write(out);
    out << m_bInverted << m_charSet << m_data << m_fontName << m_italic
        << m_strForm << m_strLaTeX << m_strMathML;
}

bool TextBox::read(QDataStream& in)
{
    if (!Box::read(in))
        return false;
    in >> m_bInverted >> m_charSet >> m_data >> m_fontName >> m_italic
       >> m_strForm >> m_strLaTeX >> m_strMathML;
    return in.status() == QDataStream::Ok;
}

// ---------------------------------------------------------------------------
// MI / MN / MO / Entity
// ---------------------------------------------------------------------------
MI::MI(const QString& st)
{
    setData(st);
    const ushort ch = st.isEmpty() ? 0 : st.at(0).unicode();
    m_charSet = 0;
    m_fontName = QStringLiteral("Times New Roman");
    m_italic = (((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch > 127) ? 1 : 0);
}

QString MI::toMathML(int level)
{
    return indent(level) + QStringLiteral("<mi>") + m_data + QStringLiteral("</mi>");
}

MN::MN(const QString& st)
{
    setData(st);
    m_charSet = 0;
    m_fontName = QStringLiteral("Times New Roman");
    m_italic = 0;
}

QString MN::toMathML(int level)
{
    return indent(level) + QStringLiteral("<mn>") + m_data + QStringLiteral("</mn>");
}

MO::MO() = default;

MO::MO(const QString& st, const QString& mathml, const QString& latex, const QString& form)
{
    m_charSet = Render::kSymbolCharset;
    m_fontName = QStringLiteral("Lucida Bright Math Symbol");
    m_strMathML = mathml.isEmpty() ? st : mathml;
    m_strLaTeX = latex.isEmpty() ? st : latex;
    m_strForm = form;

    if (st == QLatin1String("+")) {
        setData(QString(QChar(0x21)));
    } else if (st == QLatin1String("-")) {
        setData(QString(QChar(0x23)));
        if (mathml.isEmpty())
            m_strMathML = QStringLiteral("&minus;");
    } else if (st == QLatin1String("*")) {
        setData(QString(QChar(0x25)));
        if (mathml.isEmpty())
            m_strMathML = QStringLiteral("&times;");
    } else if (st == QLatin1String("=")) {
        setData(QString(QChar(0x22)));
    } else if (st == QLatin1String("<")) {
        m_charSet = 0;
        m_fontName = QStringLiteral("Times New Roman");
        setData(QStringLiteral("<"));
    } else if (st == QLatin1String("<=")) {
        m_charSet = 0;
        m_fontName = QStringLiteral("Times New Roman");
        setData(QString::fromUtf8("\xE2\x89\xA4"));
    } else if (st == QLatin1String(">")) {
        m_charSet = 0;
        m_fontName = QStringLiteral("Times New Roman");
        setData(QStringLiteral(">"));
    } else if (st == QLatin1String(">=")) {
        m_charSet = 0;
        m_fontName = QStringLiteral("Times New Roman");
        setData(QString::fromUtf8("\xE2\x89\xA5"));
    } else {
        m_fontName = QStringLiteral("Times New Roman");
        m_charSet = 0;
        setData(st);
    }
    m_italic = 0;
}

void MO::layout(QPainter* painter)
{
    if (isTemplate()) {
        m_charSet = 0;
        m_fontName = QStringLiteral("Times New Roman");
        m_italic = 1;
    }
    TextBox::layout(painter);
    if (!isTemplate()) {
        const int w = width();
        if (m_data.size() == 1)
            setWidth(w + 2);
        else
            setWidth(w + 4);
    }
}

void MO::draw(QPainter* painter)
{
    if (isTemplate()) {
        m_charSet = 0;
        m_fontName = QStringLiteral("Times New Roman");
        m_italic = 1;
    }
    TextBox::draw(painter);
}

QString MO::toMathML(int level)
{
    const QString tab = indent(level);
    if (m_strMathML == QLatin1String("(") || m_strMathML == QLatin1String(")") ||
        m_strMathML == QLatin1String("[") || m_strMathML == QLatin1String("]") ||
        m_strMathML == QLatin1String("{") || m_strMathML == QLatin1String("}") ||
        m_strMathML == QLatin1String("|"))
        return tab + QStringLiteral("<mo stretchy=\"false\">") + m_strMathML + QStringLiteral("</mo>");
    return tab + QStringLiteral("<mo>") + m_strMathML + QStringLiteral("</mo>");
}

Entity::Entity() = default;

Entity::Entity(quint8 code, const QString& fontName, const QString& entity,
               const QString& mathml, const QString& latex, bool isOperator, bool inverted)
{
    if (code == 0)
        setData(QString());
    else
        setData(QString(QChar(code)));
    m_fontName = fontName;
    m_bOperator = isOperator;
    m_charSet = Render::kSymbolCharset;
    m_charCode = code;
    m_italic = 0;
    m_strMathML = mathml;
    m_strLaTeX = latex;
    m_bInverted = inverted;
    m_strEntity = entity;
}

void Entity::layout(QPainter* painter)
{
    if (isTemplate()) {
        m_charSet = 0;
        m_fontName = QStringLiteral("Times New Roman");
        m_italic = 1;
    }
    TextBox::layout(painter);
    if (!isTemplate() && m_bOperator)
        setWidth(width() + 2);
}

void Entity::draw(QPainter* painter)
{
    if (isTemplate()) {
        m_charSet = 0;
        m_fontName = QStringLiteral("Times New Roman");
        m_italic = 1;
    }
    TextBox::draw(painter);
}

void Entity::setFontSize(int n)
{
    Box::setFontSize(n);
}

QString Entity::className() const
{
    return m_bOperator ? QStringLiteral("MO") : QStringLiteral("MI");
}

QString Entity::toMathML(int level)
{
    const QString tab = indent(level);
    if (m_bOperator)
        return tab + QStringLiteral("<mo>&") + m_strMathML + QStringLiteral(";</mo>");
    return tab + QStringLiteral("<mi>&") + m_strMathML + QStringLiteral(";</mi>");
}

void Entity::write(QDataStream& out) const
{
    TextBox::write(out);
    out << m_bOperator << m_charCode << m_strEntity << m_strLaTeX << m_strMathML;
}

bool Entity::read(QDataStream& in)
{
    if (!TextBox::read(in))
        return false;
    in >> m_bOperator >> m_charCode >> m_strEntity >> m_strLaTeX >> m_strMathML;
    return in.status() == QDataStream::Ok;
}

// ---------------------------------------------------------------------------
// MRow
// ---------------------------------------------------------------------------
MRow::MRow(Box* box1)
{
    addBox(box1);
}

MRow::MRow(Box* box1, Box* box2)
{
    addBox(box1);
    addBox(box2);
}

MRow::MRow(Box* box1, Box* box2, Box* box3)
{
    addBox(box1);
    addBox(box2);
    addBox(box3);
}

void MRow::layout(QPainter* painter)
{
    CompositeBox::layout(painter);
    int maxAscent = 0;
    int maxDescent = 0;
    int maxWidth = 0;
    for (Box* box : m_children) {
        if (box->ascent() > maxAscent)
            maxAscent = box->ascent();
        if (box->descent() > maxDescent)
            maxDescent = box->descent();
        maxWidth += box->width();
    }
    setWidth(maxWidth);
    setHeight(maxAscent + maxDescent);
    setAscent(maxAscent);
}

void MRow::draw(QPainter* painter)
{
    CompositeBox::draw(painter);
}

void MRow::setCoord(int cx, int cy)
{
    Box::setCoord(cx, cy);
    int x = 0;
    for (Box* box : m_children) {
        box->setCoord(cx + x, cy + ascent() - box->ascent());
        x += box->width();
    }
}

QString MRow::toMathML(int level)
{
    const QString tab = indent(level);
    const bool omit = (childrenCount() == 1 && boxAt(0)->className() != QLatin1String("MSymbol"));
    QString st;
    if (!omit)
        st = tab + QStringLiteral("<mrow>") + kCrlf;
    for (int i = 0; i < childrenCount(); ++i) {
        if (!omit)
            st += boxAt(i)->toMathML(level + 1) + kCrlf;
        else
            st += boxAt(i)->toMathML(level);
    }
    if (!omit)
        st += tab + QStringLiteral("</mrow>");
    return st;
}

// ---------------------------------------------------------------------------
// MFrac
// ---------------------------------------------------------------------------
MFrac::MFrac(Box* box1, Box* box2)
{
    addBox(box1);
    addBox(box2);
}

int MFrac::penWidth() const
{
    int k = fontSize() / 12;
    return k == 0 ? 1 : k;
}

int MFrac::gap() const
{
    int k = fontSize() / 6;
    return k == 0 ? 1 : k;
}

void MFrac::layout(QPainter* painter)
{
    CompositeBox::layout(painter);
    const int p = penWidth();
    const int g = gap();
    Box* box1 = boxAt(0);
    Box* box2 = boxAt(1);
    const int maxWidth = qMax(box1->width(), box2->width());
    setWidth(maxWidth);
    setHeight(box1->height() + box2->height() + 2 * g + p);

    QFont sf = Render::makeFont(QStringLiteral("Lucida Bright Math Symbol"), fontSize(), false, false);
    QFontMetrics fm(sf);
    setAscent(box1->height() + g + p / 2 - 1 + fm.ascent() - fm.height() / 2);
}

void MFrac::draw(QPainter* painter)
{
    CompositeBox::draw(painter);
    if (!painter)
        return;
    const int p = penWidth();
    const int g = gap();
    Box* box1 = boxAt(0);
    const int x = left();
    const int y = top() + box1->height() + g;
    painter->save();
    painter->setPen(Qt::NoPen);
    painter->setBrush(fgColor(this));
    painter->drawRect(x, y, width(), p);
    painter->restore();
}

void MFrac::setCoord(int cx, int cy)
{
    Box::setCoord(cx, cy);
    const int p = penWidth();
    const int g = gap();
    Box* box1 = boxAt(0);
    Box* box2 = boxAt(1);
    const int maxWidth = width();
    box1->setCoord(cx + (maxWidth - box1->width()) / 2, cy);
    box2->setCoord(cx + (maxWidth - box2->width()) / 2,
                   cy + box1->height() + 2 * g + p);
}

QString MFrac::toMathML(int level)
{
    const QString tab = indent(level);
    return tab + QStringLiteral("<mfrac>") + kCrlf + boxAt(0)->toMathML(level + 1) + kCrlf +
           boxAt(1)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("</mfrac>");
}

// ---------------------------------------------------------------------------
// MRoot
// ---------------------------------------------------------------------------
MRoot::MRoot(Box* box1, Box* box2)
{
    m_nType = 2;
    if (box2) {
        m_nType = 1;
        addBox(box2);
    }
    addBox(box1);
}

void MRoot::setFontSize(int n)
{
    Box::setFontSize(n);
    int k = n / 2;
    if (k < 7)
        k = 7;
    if (m_nType == 2) {
        boxAt(0)->setFontSize(n);
    } else if (m_nType == 1) {
        boxAt(0)->setFontSize(k);
        boxAt(1)->setFontSize(n);
    }
}

int MRoot::penWidth() const
{
    int k = fontSize() / 12;
    return k == 0 ? 1 : k;
}

int MRoot::gap() const
{
    int g = fontSize() / 6;
    return g == 0 ? 1 : g;
}

void MRoot::layout(QPainter* painter)
{
    CompositeBox::layout(painter);
    Box* box1 = nullptr;
    Box* box2 = nullptr;
    if (m_nType == 1) {
        box1 = boxAt(1);
        box2 = boxAt(0);
    } else {
        box1 = boxAt(0);
    }
    const int h1 = box1->height();
    const int w1 = box1->width();
    const int a1 = box1->ascent();
    int h2 = 0, w2 = 0, a2 = 0;
    if (box2) {
        h2 = box2->height();
        w2 = box2->width();
        a2 = box2->ascent();
    }
    (void)a2;
    const int k = penWidth();
    const int g = gap();
    m_rh = (h1 + g + k) / 3;

    QFont tf = Render::makeFont(QStringLiteral("Times New Roman"), fontSize(), false, false);
    QFontMetrics tfm(tf);
    m_rw = tfm.horizontalAdvance(QStringLiteral("W"));
    if (m_rw > 1.5 * m_rh)
        m_rw = static_cast<int>(1.5 * m_rh);

    const int riw = 2 * m_rw / 3 - 1 - 2 * k;
    int w;
    if (w2 / 2 > riw)
        w = w2 - riw + m_rw + w1 - 2 * k;
    else if (w2 / 2 < 2 * k)
        w = m_rw + w1;
    else
        w = w2 / 2 - 2 * k + m_rw + w1;
    int h = h1 + g + k;
    int a = a1 + g + k;
    const int d = (h2 + g + m_rh) - h;
    if (d > 0) {
        h += d;
        a += d;
    }
    setWidth(w + 2);
    setHeight(h);
    setAscent(a);
}

void MRoot::setCoord(int cx, int cy)
{
    Box::setCoord(cx, cy);
    const int k = penWidth();
    const int g = gap();
    const int riw = 2 * m_rw / 3 - 1 - 2 * k;
    Box* box1 = nullptr;
    Box* box2 = nullptr;
    if (m_nType == 1) {
        box1 = boxAt(1);
        box2 = boxAt(0);
    } else {
        box1 = boxAt(0);
    }
    int x1;
    if (box2) {
        const int x2 = cx;
        const int w2 = box2->width();
        const int y2 = cy + height() - m_rh - g - box2->height();
        box2->setCoord(x2, y2);
        if (w2 / 2 > riw)
            x1 = cx + w2 - riw - 2 * k + m_rw;
        else if (w2 / 2 < 2 * k)
            x1 = cx + m_rw;
        else
            x1 = cx + w2 / 2 - 2 * k + m_rw;
    } else {
        x1 = cx + m_rw;
    }
    const int y1 = cy + ascent() - box1->ascent();
    box1->setCoord(x1 + 1, y1);
}

void MRoot::draw(QPainter* painter)
{
    CompositeBox::draw(painter);
    if (!painter)
        return;
    const int k = penWidth();
    const int g = gap();
    Box* box1 = (m_nType == 1) ? boxAt(1) : boxAt(0);
    const int x = box1->left();
    const int y = box1->top() - g - k + 1;
    QPolygon pt;
    pt << QPoint(x, y)
       << QPoint(x + box1->width(), y)
       << QPoint(x + box1->width(), y + k - 1)
       << QPoint(x, y + k - 1)
       << QPoint(x - m_rw / 2, y + box1->height() + g)
       << QPoint(x - m_rw + 2 * k, y + box1->height() + g - m_rh + 2 * k)
       << QPoint(x - m_rw, y + box1->height() + g - m_rh + 2 * k + k)
       << QPoint(x - m_rw, y + box1->height() + g - m_rh + 2 * k)
       << QPoint(x - m_rw + 2 * k, y + box1->height() + g - m_rh)
       << QPoint(x - m_rw / 2, y + box1->height() + g);
    Render::fillPolygon(painter, pt, fgColor(this), true);
}

QString MRoot::toMathML(int level)
{
    const QString tab = indent(level);
    if (boxAt(1) == nullptr) {
        return tab + QStringLiteral("<msqrt>") + kCrlf + boxAt(0)->toMathML(level + 1) + kCrlf +
               tab + QStringLiteral("</msqrt>");
    }
    return tab + QStringLiteral("<mroot>") + kCrlf + boxAt(0)->toMathML(level + 1) + kCrlf +
           boxAt(1)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("</mroot>");
}

void MRoot::write(QDataStream& out) const
{
    CompositeBox::write(out);
    out << m_nType;
}

bool MRoot::read(QDataStream& in)
{
    if (!CompositeBox::read(in))
        return false;
    in >> m_nType;
    return in.status() == QDataStream::Ok;
}

// ---------------------------------------------------------------------------
// MSubSup
// ---------------------------------------------------------------------------
MSubSup::MSubSup(Box* box1, Box* box2, Box* box3)
{
    addBox(box1);
    if (box1 && box2 && box3) {
        m_nType = 3;
        addBox(box2);
        addBox(box3);
    } else if (box1 && box2) {
        m_nType = 1;
        addBox(box2);
    } else if (box1 && box3) {
        m_nType = 2;
        addBox(box3);
    }
}

void MSubSup::layout(QPainter* painter)
{
    CompositeBox::layout(painter);
    QFont tf = Render::makeFont(QStringLiteral("Times New Roman"), fontSize(), false, false);
    QFontMetrics tfm(tf);
    const int tmAscent = tfm.ascent();
    const int tmDescent = tfm.descent();

    Box* box1 = boxAt(0);
    Box* box2 = nullptr;
    Box* box3 = nullptr;
    if (m_nType == 3) {
        box2 = boxAt(1);
        box3 = boxAt(2);
    } else if (m_nType == 1) {
        box2 = boxAt(1);
    } else if (m_nType == 2) {
        box3 = boxAt(1);
    }
    const int h1 = box1->height();
    const int w1 = box1->width();
    const int a1 = box1->ascent();
    int h2 = 0, w2 = 0;
    if (box2) {
        h2 = box2->height();
        w2 = box2->width();
    }
    int h3 = 0, w3 = 0;
    if (box3) {
        h3 = box3->height();
        w3 = box3->width();
    }
    const int mWidth = w1 + qMax(w2, w3) + 1;
    int mHeight = h1;
    int mAscent = a1;
    m_e1 = tmAscent / 2;
    m_e2 = tmDescent;
    if (m_e1 < h3) {
        mHeight += h3 - m_e1;
        mAscent += h3 - m_e1;
    }
    if (box2) {
        const int l = h2 - m_e1 * 3 / 4 - m_e2 * 3 / 4;
        if (l > 0)
            mHeight += l;
    }
    setHeight(mHeight);
    setWidth(mWidth);
    setAscent(mAscent);
}

void MSubSup::setCoord(int cx, int cy)
{
    Box::setCoord(cx, cy);
    Box* box1 = boxAt(0);
    Box* box2 = nullptr;
    Box* box3 = nullptr;
    if (m_nType == 3) {
        box2 = boxAt(1);
        box3 = boxAt(2);
    } else if (m_nType == 1) {
        box2 = boxAt(1);
    } else if (m_nType == 2) {
        box3 = boxAt(1);
    }
    box1->setCoord(cx, cy + ascent() - box1->ascent());
    const int x = cx + box1->width() + 1;
    if (box3) {
        const int y = box1->top() + m_e1 - box3->height();
        box3->setCoord(x, y);
    }
    if (box2) {
        const int y = cy + height() - box2->height();
        box2->setCoord(x - 1, y);
    }
}

void MSubSup::setFontSize(int n)
{
    Box::setFontSize(n);
    boxAt(0)->setFontSize(n);
    int m = 3 * n / 4;
    if (m < 7)
        m = 7;
    for (int i = 1; i < childrenCount(); ++i)
        boxAt(i)->setFontSize(m);
}

QString MSubSup::toMathML(int level)
{
    const QString tab = indent(level);
    if (m_nType == 2) {
        return tab + QStringLiteral("<msup>\r\n") + boxAt(0)->toMathML(level + 1) + kCrlf +
               boxAt(1)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("</msup>");
    }
    if (m_nType == 1) {
        return tab + QStringLiteral("<msub>\r\n") + boxAt(0)->toMathML(level + 1) + kCrlf +
               boxAt(1)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("</msub>");
    }
    return tab + QStringLiteral("<msubsup>\r\n") + boxAt(0)->toMathML(level + 1) + kCrlf +
           boxAt(1)->toMathML(level + 1) + kCrlf + boxAt(2)->toMathML(level + 1) + kCrlf +
           tab + QStringLiteral("</msubsup>");
}

void MSubSup::write(QDataStream& out) const
{
    CompositeBox::write(out);
    out << m_nType;
}

bool MSubSup::read(QDataStream& in)
{
    if (!CompositeBox::read(in))
        return false;
    in >> m_nType;
    return in.status() == QDataStream::Ok;
}

// ---------------------------------------------------------------------------
// MUnderOver
// ---------------------------------------------------------------------------
MUnderOver::MUnderOver(Box* box1, Box* box2, Box* box3)
{
    if (box1 && box2 && box3) {
        m_nType = 1;
        addBox(box2);
        addBox(box1);
        addBox(box3);
    } else if (box1 && box2) {
        m_nType = 3;
        addBox(box2);
        addBox(box1);
    } else if (box1 && box3) {
        m_nType = 2;
        addBox(box1);
        addBox(box3);
    }
}

int MUnderOver::gap() const
{
    int g = fontSize() / 6;
    return g == 0 ? 1 : g;
}

void MUnderOver::layout(QPainter* painter)
{
    CompositeBox::layout(painter);
    Box* box1 = nullptr;
    Box* box2 = nullptr;
    if (m_nType == 1 || m_nType == 3) {
        box1 = boxAt(1);
        box2 = boxAt(0);
    } else {
        box1 = boxAt(0);
    }
    int w = 0;
    int h = 0;
    const int g = gap();
    for (int i = 0; i < childrenCount(); ++i) {
        Box* box = boxAt(i);
        if (box->width() > w)
            w = box->width();
        h += box->height() + g;
    }
    h -= g;
    int a;
    if (m_nType == 1 || m_nType == 3)
        a = box1->ascent() + g + box2->height();
    else
        a = box1->ascent();
    setWidth(w);
    setHeight(h);
    setAscent(a);
}

void MUnderOver::setFontSize(int n)
{
    Box::setFontSize(n);
    int k = 3 * n / 4;
    if (k < 7)
        k = 7;
    Box* box1 = nullptr;
    Box* box2 = nullptr;
    Box* box3 = nullptr;
    if (m_nType == 1) {
        box1 = boxAt(1);
        box2 = boxAt(0);
        box3 = boxAt(2);
    } else if (m_nType == 3) {
        box1 = boxAt(1);
        box2 = boxAt(0);
    } else {
        box1 = boxAt(0);
        box3 = boxAt(1);
    }
    box1->setFontSize(n);
    if (box2)
        box2->setFontSize(k);
    if (box3)
        box3->setFontSize(k);
}

void MUnderOver::setCoord(int cx, int cy)
{
    Box::setCoord(cx, cy);
    Box* box1 = nullptr;
    Box* box2 = nullptr;
    Box* box3 = nullptr;
    if (m_nType == 1) {
        box1 = boxAt(1);
        box2 = boxAt(0);
        box3 = boxAt(2);
    } else if (m_nType == 3) {
        box1 = boxAt(1);
        box2 = boxAt(0);
    } else {
        box1 = boxAt(0);
        box3 = boxAt(1);
    }
    if (box2) {
        const int e = (width() - box2->width()) / 2;
        box2->setCoord(cx + e, cy);
    }
    int e = (width() - box1->width()) / 2;
    box1->setCoord(cx + e, cy + ascent() - box1->ascent());
    if (box3) {
        e = (width() - box3->width()) / 2;
        box3->setCoord(cx + e, box1->top() + box1->height() + gap());
    }
}

QString MUnderOver::toMathML(int level)
{
    const QString tab = indent(level);
    if (m_nType == 1) {
        return tab + QStringLiteral("<munderover>") + kCrlf + boxAt(0)->toMathML(level + 1) + kCrlf +
               boxAt(1)->toMathML(level + 1) + kCrlf + boxAt(2)->toMathML(level + 1) + kCrlf +
               tab + QStringLiteral("</munderover>");
    }
    if (m_nType == 2) {
        return tab + QStringLiteral("<munder>") + kCrlf + boxAt(0)->toMathML(level + 1) + kCrlf +
               boxAt(1)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("</munder>");
    }
    return tab + QStringLiteral("<mover>") + kCrlf + boxAt(0)->toMathML(level + 1) + kCrlf +
           boxAt(1)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("</mover>");
}

void MUnderOver::write(QDataStream& out) const
{
    CompositeBox::write(out);
    out << m_nType;
}

bool MUnderOver::read(QDataStream& in)
{
    if (!CompositeBox::read(in))
        return false;
    in >> m_nType;
    return in.status() == QDataStream::Ok;
}

// ---------------------------------------------------------------------------
// MSymbol
// ---------------------------------------------------------------------------
MSymbol::MSymbol(Box* box1, Box* box2, Box* box3, quint8 symbol)
{
    if (box1 && box2 && box3) {
        addBox(box3);
        addBox(box2);
        addBox(box1);
        m_nType = 4;
    } else if (box1 && box2) {
        addBox(box2);
        addBox(box1);
        m_nType = 3;
    } else if (box1 && box3) {
        addBox(box3);
        addBox(box1);
        m_nType = 2;
    } else if (box1) {
        addBox(box1);
        m_nType = 1;
    }
    m_symbolChar = symbol;
}

void MSymbol::layout(QPainter* painter)
{
    CompositeBox::layout(painter);
    Box* box1 = nullptr;
    Box* box2 = nullptr;
    Box* box3 = nullptr;
    int w = 0;
    int h1 = 0, h2 = 0;
    const int g = 0;
    if (m_nType == 4) {
        box1 = boxAt(2);
        box2 = boxAt(1);
        box3 = boxAt(0);
        w = qMax(box2->width(), box3->width());
        h1 = box3->height();
        h2 = box2->height();
    } else if (m_nType == 3) {
        box1 = boxAt(1);
        box2 = boxAt(0);
        w = box2->width();
        h2 = box2->height();
    } else if (m_nType == 2) {
        box1 = boxAt(1);
        box3 = boxAt(0);
        w = box3->width();
        h1 = box3->height();
    } else {
        box1 = boxAt(0);
    }

    QFont bigFont = Render::makeFont(QStringLiteral("Lucida Bright Math Symbol"),
                                     fontSize() * 2, false, true);
    bigFont.setWeight(static_cast<QFont::Weight>(800));
    QFontMetrics bigFm(bigFont);
    const QString sym = Render::symbolText(QString(QChar(m_symbolChar)));
    const int szCx = bigFm.horizontalAdvance(sym);
    const int szCy = bigFm.height();

    QFont normalFont = Render::makeFont(QStringLiteral("Lucida Bright Math Symbol"),
                                        fontSize(), false, false);
    QFontMetrics normalFm(normalFont);
    const int tmAscent = normalFm.ascent();
    const int tmHeight = normalFm.height();

    m_nWidthSymbol = szCx;
    m_nHeightSymbol = szCy;
    if (w < szCx)
        w = szCx;
    w = w + 2 + box1->width();
    m_nExtra = tmAscent - tmHeight / 2;

    if (h1 > 0)
        h1 += g + szCy / 2 + m_nExtra;
    else
        h1 = szCy / 2 + m_nExtra;
    if (h2 > 0)
        h2 += g + szCy / 2 - m_nExtra;
    else
        h2 = szCy / 2 - m_nExtra;

    const int h3 = box1->ascent();
    const int h4 = box1->descent();
    const int as = qMax(h3, h1);
    const int ds = qMax(h4, h2);
    setHeight(as + ds);
    setAscent(as);
    setWidth(w);
}

void MSymbol::draw(QPainter* painter)
{
    CompositeBox::draw(painter);
    if (!painter)
        return;
    QFont bigFont = Render::makeFont(QStringLiteral("Lucida Bright Math Symbol"),
                                     fontSize() * 2, false, true);
    bigFont.setWeight(static_cast<QFont::Weight>(800));
    QFontMetrics bigFm(bigFont);
    const QString sym = Render::symbolText(QString(QChar(m_symbolChar)));
    painter->save();
    painter->setFont(bigFont);
    painter->setPen(fgColor(this));
    painter->drawText(m_nLeftSymbol, m_nTopSymbol + bigFm.ascent(), sym);
    painter->restore();
}

void MSymbol::setCoord(int cx, int cy)
{
    Box::setCoord(cx, cy);
    Box* box1 = nullptr;
    Box* box2 = nullptr;
    Box* box3 = nullptr;
    int w = 0;
    int h1 = 0;
    const int g = 0;
    if (m_nType == 4) {
        box1 = boxAt(2);
        box2 = boxAt(1);
        box3 = boxAt(0);
        w = qMax(box2->width(), box3->width());
        h1 = box3->height();
    } else if (m_nType == 3) {
        box1 = boxAt(1);
        box2 = boxAt(0);
        w = box2->width();
    } else if (m_nType == 2) {
        box1 = boxAt(1);
        box3 = boxAt(0);
        w = box3->width();
        h1 = box3->height();
    } else {
        box1 = boxAt(0);
    }
    if (w < m_nWidthSymbol)
        w = m_nWidthSymbol;

    box1->setCoord(cx + w + 2, cy + ascent() - box1->ascent());
    if (box2)
        box2->setCoord(cx + (w - box2->width()) / 2,
                       cy + ascent() + g + m_nHeightSymbol / 2 - m_nExtra);
    if (box3)
        box3->setCoord(cx + (w - box3->width()) / 2,
                       cy + ascent() - m_nHeightSymbol / 2 - g - h1 - m_nExtra);

    m_nLeftSymbol = cx + (w - m_nWidthSymbol) / 2;
    m_nTopSymbol = cy + ascent() - m_nHeightSymbol / 2 - m_nExtra;
}

void MSymbol::setFontSize(int n)
{
    Box::setFontSize(n);
    boxAt(childrenCount() - 1)->setFontSize(n);
    int k = n * 3 / 4;
    if (k < 7)
        k = 7;
    for (int i = childrenCount() - 2; i >= 0; --i)
        boxAt(i)->setFontSize(k);
}

QString MSymbol::toMathML(int level)
{
    const QString tab = indent(level);
    QString fun;
    switch (m_symbolChar) {
    case 0xAA: fun = QStringLiteral("&sum;"); break;
    case 0xA9: fun = QStringLiteral("&prod;"); break;
    case 0x7E: fun = QStringLiteral("&cup;"); break;
    case 0x80: fun = QStringLiteral("&cap;"); break;
    case 0x97: fun = QStringLiteral("&int;"); break;
    case 0xB0: fun = QStringLiteral("&Int;"); break;
    case 0xB1: fun = QStringLiteral("&tint;"); break;
    default: fun.clear(); break;
    }
    fun = QStringLiteral("<mo>") + fun + QStringLiteral("</mo>") + kCrlf;
    if (m_nType == 4) {
        return tab + QStringLiteral("<munderover>") + kCrlf + tab + QStringLiteral("  ") + fun +
               boxAt(1)->toMathML(level + 1) + kCrlf + boxAt(0)->toMathML(level + 1) + kCrlf +
               tab + QStringLiteral("</munderover>") + kCrlf + boxAt(2)->toMathML(level);
    }
    if (m_nType == 3) {
        return tab + QStringLiteral("<munder>") + kCrlf + tab + QStringLiteral("  ") + fun +
               boxAt(0)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("</munder>") + kCrlf +
               boxAt(1)->toMathML(level);
    }
    if (m_nType == 2) {
        return tab + QStringLiteral("<mover>") + kCrlf + tab + QStringLiteral("  ") + fun +
               boxAt(0)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("</mover>") + kCrlf +
               boxAt(1)->toMathML(level);
    }
    return tab + fun + kCrlf + boxAt(0)->toMathML(level);
}

void MSymbol::write(QDataStream& out) const
{
    CompositeBox::write(out);
    out << m_symbolChar << m_nType;
}

bool MSymbol::read(QDataStream& in)
{
    if (!CompositeBox::read(in))
        return false;
    in >> m_symbolChar >> m_nType;
    return in.status() == QDataStream::Ok;
}

// ---------------------------------------------------------------------------
// MBrace
// ---------------------------------------------------------------------------
MBrace::MBrace(Box* box, int nType)
{
    m_nType = nType;
    addBox(box);
    switch (m_nType) {
    case 0:
        m_BraceReplace1 = '(';
        m_BraceReplace2 = ')';
        break;
    case 1:
        m_BraceReplace1 = '|';
        m_BraceReplace2 = '|';
        break;
    case 2:
        m_BraceReplace1 = '[';
        m_BraceReplace2 = ']';
        break;
    case 3:
        m_BraceChar1 = 0x51; m_BraceChar2 = 0x5D; m_BraceChar3 = 0x61;
        m_BraceChar4 = 0x52; m_BraceChar5 = 0x5E; m_BraceChar6 = 0x62;
        m_BraceReplace1 = '{';
        m_BraceReplace2 = '}';
        break;
    case 4:
        m_BraceReplace1 = '(';
        break;
    case 5:
        m_BraceReplace1 = '|';
        break;
    case 6:
        m_BraceReplace1 = '[';
        break;
    case 7:
        m_BraceReplace1 = '{';
        break;
    case 8:
        m_BraceReplace2 = ')';
        break;
    case 9:
        m_BraceReplace2 = '|';
        break;
    case 10:
        m_BraceReplace2 = ']';
        break;
    case 11:
        m_BraceReplace2 = '}';
        break;
    default:
        break;
    }
}

int MBrace::penWidth() const
{
    int k = fontSize() / 12;
    return k == 0 ? 1 : k;
}

void MBrace::layout(QPainter* painter)
{
    CompositeBox::layout(painter);
    Box* box0 = boxAt(0);

    QFont ef = Render::makeFont(QStringLiteral("Lucida Math Bright Extension"),
                                fontSize(), false, true);
    QFontMetrics efm(ef);
    QString s1;
    if (m_BraceChar1 > 0)
        s1 = Render::symbolText(QString(QChar(m_BraceChar1)));
    else
        s1 = QStringLiteral("X");
    const int sz1cx = efm.horizontalAdvance(s1);
    const int sz1cy = efm.height();

    QFont tf = Render::makeFont(QStringLiteral("Times New Roman"), fontSize(), false, false);
    QFontMetrics tfm(tf);
    const ushort rc = m_BraceReplace1 > 0 ? m_BraceReplace1 : m_BraceReplace2;
    const QString s2 = rc ? QString(QChar(rc)) : QStringLiteral("X");
    const int sz2cx = tfm.horizontalAdvance(s2);
    const int sz2cy = tfm.height();

    int h;
    if ((sz2cy + 1) >= box0->height() && m_nType != 1 && m_nType != 5 && m_nType != 9) {
        m_bUseReplace = true;
        h = qMax(sz2cy, box0->height());
        m_BraceWidth = sz2cx;
    } else {
        m_bUseReplace = false;
        h = box0->height();
        m_BraceWidth = sz1cx;
        if (m_nType == 1)
            m_BraceWidth /= 2;
    }
    int w;
    if (m_nType < 4)
        w = 2 * m_BraceWidth + box0->width();
    else
        w = m_BraceWidth + box0->width();
    setHeight(h);
    setWidth(w);
    setAscent(box0->ascent());
}

void MBrace::draw(QPainter* painter)
{
    CompositeBox::draw(painter);
    if (!painter)
        return;
    const int k = penWidth();
    const int h = height();
    const int w = width();
    const int xLeft = left();
    const int yTop = top();
    const QColor cl = fgColor(this);
    Box* box0 = boxAt(0);

    if (m_bUseReplace) {
        QFont tf = Render::makeFont(QStringLiteral("Times New Roman"), fontSize(), false, false);
        QFontMetrics tfm(tf);
        painter->save();
        painter->setFont(tf);
        painter->setPen(cl);
        const int baseline = yTop + tfm.ascent();
        if (m_nType <= 7 && m_BraceReplace1 > 0)
            painter->drawText(xLeft, baseline, QString(QChar(m_BraceReplace1)));
        if (m_nType < 4) {
            if (m_BraceReplace2 > 0)
                painter->drawText(xLeft + m_BraceWidth + box0->width(), baseline,
                                  QString(QChar(m_BraceReplace2)));
        } else if (m_nType > 7) {
            if (m_BraceReplace2 > 0)
                painter->drawText(xLeft + box0->width(), baseline, QString(QChar(m_BraceReplace2)));
        }
        painter->restore();
        return;
    }

    int bl, br;
    if (m_nType < 4) {
        bl = m_BraceWidth;
        br = bl;
    } else if (m_nType < 8) {
        bl = m_BraceWidth;
        br = 0;
    } else {
        bl = 0;
        br = m_BraceWidth;
    }
    int x = xLeft;
    int x1 = xLeft;
    if (m_nType == 1 || m_nType == 5 || m_nType == 9) {
        if (br > 0)
            x1 = xLeft + w - br / 2 - k / 2;
        if (bl > 0)
            x = xLeft + bl / 2 - k / 2;
    } else if (m_nType == 2 || m_nType == 6 || m_nType == 10) {
        if (bl > 0)
            x = xLeft + k;
        if (br > 0)
            x1 = xLeft + w - 2 * k;
    }

    painter->save();
    painter->setPen(Qt::NoPen);
    painter->setBrush(cl);

    auto fillRect = [&](int rx, int ry, int rw, int rh) {
        if (rw > 0 && rh > 0)
            painter->drawRect(rx, ry, rw, rh);
    };

    if (m_nType == 1 || m_nType == 2 || m_nType == 5 || m_nType == 6)
        fillRect(x, yTop, k, h);
    if (m_nType == 1 || m_nType == 2 || m_nType == 9 || m_nType == 10)
        fillRect(x1, yTop, k, h);
    if (m_nType == 2 || m_nType == 6) {
        fillRect(x, yTop, m_BraceWidth / 2, k);
        fillRect(x, yTop + h - k, m_BraceWidth / 2, k);
    }
    if (m_nType == 2 || m_nType == 10) {
        const int rx = x1 - m_BraceWidth / 2 + k;
        const int rw = m_BraceWidth / 2 - k;
        fillRect(rx, yTop, rw, k);
        fillRect(rx, yTop + h - k, rw, k);
    }
    painter->restore();

    if (m_nType == 0 || m_nType == 4 || m_nType == 8) {
        const QColor outer = cl;
        const QColor inner = isSelected() ? QColor(Qt::black) : QColor(Qt::white);
        const int r = m_BraceWidth - 4 * k;
        if (m_nType == 0 || m_nType == 4) {
            const int x0 = xLeft + 2 * k + r;
            const int y0 = yTop + 2 * k + r;
            Render::drawGdiChord(painter, x0 - r - k, y0 - r - k, x0 + r + k, y0 + r + k,
                                 x0 - k, y0 - r - k, x0 - r - k, y0, outer);
            int xx = x0 + k;
            int yy = y0;
            Render::drawGdiChord(painter, xx - r - k, yy - r - k, xx + r + k, yy + r + k,
                                 xx - k, yy - r - k, xx - r - k, yy, inner);
            xx = x0 - r - k;
            painter->fillRect(QRect(xx, y0 - k, k, y0 - k + h - 2 * k - 2 * r - (y0 - k)), cl);
            const int y1 = h - 2 * k - r + yTop;
            Render::drawGdiChord(painter, x0 - r - k, y1 - r - k, x0 + r + k, y1 + r + k,
                                 x0 - r - k, y1, x0 - k, y1 + r + k, outer);
            xx = x0 + k;
            yy = y1;
            Render::drawGdiChord(painter, xx - r - k, yy - r - k, xx + r + k, yy + r + k,
                                 xx - r - k, yy, xx - k, yy + r + k, inner);
        }
        if (m_nType == 0 || m_nType == 8) {
            const int x0 = xLeft + w - 2 * k - r;
            const int y0 = yTop + 2 * k + r;
            Render::drawGdiChord(painter, x0 - r - k, y0 - r - k, x0 + r + k, y0 + r + k,
                                 x0 + r + k, y0, x0 + k, y0 - r - k, outer);
            int xx = x0 - k;
            int yy = y0;
            Render::drawGdiChord(painter, xx - r - k, yy - r - k, xx + r + k, yy + r + k,
                                 xx + r + k, yy, xx + k, yy - r - k, inner);
            xx = x0 + r;
            painter->fillRect(QRect(xx, y0 - k, k, y0 - k + h - 2 * k - 2 * r - (y0 - k)), cl);
            const int y1 = h - 2 * k - r + yTop;
            Render::drawGdiChord(painter, x0 - r - k, y1 - r - k, x0 + r + k, y1 + r + k,
                                 x0 + k, y1 + r + k, x0 + r + k, y1, outer);
            xx = x0 - k;
            yy = y1;
            Render::drawGdiChord(painter, xx - r - k, yy - r - k, xx + r + k, yy + r + k,
                                 xx + k, yy + r + k, xx + r + k, yy, inner);
        }
    }

    if (m_nType == 3 || m_nType == 7 || m_nType == 11) {
        const int r = m_BraceWidth - 4 * k;
        const int d = (r - k) / 2;
        if (m_nType == 3 || m_nType == 7) {
            const int x0 = xLeft + 2 * k + r;
            const int y0 = yTop;
            QPolygon pt;
            pt << QPoint(x0, y0)
               << QPoint(x0 - d - k, y0 + d)
               << QPoint(x0 - d - k, y0 + h / 2 - d)
               << QPoint(x0 - d - k - d, y0 + h / 2)
               << QPoint(x0 - d - k, y0 + h / 2 + d)
               << QPoint(x0 - d - k, y0 + h - d)
               << QPoint(x0, y0 + h)
               << QPoint(x0 - d, y0 + h - d - k)
               << QPoint(x0 - d, y0 + h / 2 + d - k)
               << QPoint(x0 - d - d + k, y0 + h / 2)
               << QPoint(x0 - d, y0 + h / 2 - d + k)
               << QPoint(x0 - d, y0 + d + k);
            Render::fillPolygon(painter, pt, cl);
        }
        if (m_nType == 3 || m_nType == 11) {
            const int x0 = xLeft + w - 2 * k - r;
            const int y0 = yTop;
            QPolygon pt;
            pt << QPoint(x0, y0)
               << QPoint(x0 + d + k, y0 + d)
               << QPoint(x0 + d + k, y0 + h / 2 - d)
               << QPoint(x0 + d + k + d, y0 + h / 2)
               << QPoint(x0 + d + k, y0 + h / 2 + d)
               << QPoint(x0 + d + k, y0 + h - d)
               << QPoint(x0, y0 + h)
               << QPoint(x0 + d, y0 + h - d - k)
               << QPoint(x0 + d, y0 + h / 2 + d - k)
               << QPoint(x0 + d + d - k, y0 + h / 2)
               << QPoint(x0 + d, y0 + h / 2 - d + k)
               << QPoint(x0 + d, y0 + d + k);
            Render::fillPolygon(painter, pt, cl);
        }
    }
}

void MBrace::setCoord(int cx, int cy)
{
    Box::setCoord(cx, cy);
    if (m_nType < 8)
        boxAt(0)->setCoord(cx + m_BraceWidth, cy);
    else
        boxAt(0)->setCoord(cx, cy);
}

QString MBrace::toMathML(int level)
{
    const QString tab = indent(level);
    QString br1, br2;
    switch (m_nType) {
    case 0: br1 = QStringLiteral("("); br2 = QStringLiteral(")"); break;
    case 1: br1 = QStringLiteral("|"); br2 = QStringLiteral("|"); break;
    case 2: br1 = QStringLiteral("["); br2 = QStringLiteral("]"); break;
    case 3: br1 = QStringLiteral("{"); br2 = QStringLiteral("}"); break;
    case 4: br1 = QStringLiteral("("); break;
    case 5: br1 = QStringLiteral("|"); break;
    case 6: br1 = QStringLiteral("["); break;
    case 7: br1 = QStringLiteral("{"); break;
    case 8: br2 = QStringLiteral(")"); break;
    case 9: br2 = QStringLiteral("|"); break;
    case 10: br2 = QStringLiteral("]"); break;
    case 11: br2 = QStringLiteral("}"); break;
    default: break;
    }
    QString rs = tab + QStringLiteral("<mrow>") + kCrlf;
    if (!br1.isEmpty())
        rs += tab + QStringLiteral("  <mo>") + br1 + QStringLiteral("</mo>") + kCrlf;
    rs += boxAt(0)->toMathML(level + 1) + kCrlf;
    if (!br2.isEmpty())
        rs += tab + QStringLiteral("  <mo>") + br2 + QStringLiteral("</mo>") + kCrlf;
    rs += tab + QStringLiteral("</mrow>");
    return rs;
}

void MBrace::write(QDataStream& out) const
{
    CompositeBox::write(out);
    out << m_BraceChar1 << m_BraceChar2 << m_BraceChar3 << m_BraceChar4
        << m_BraceChar5 << m_BraceChar6 << m_BraceReplace1 << m_BraceReplace2 << m_nType;
}

bool MBrace::read(QDataStream& in)
{
    if (!CompositeBox::read(in))
        return false;
    in >> m_BraceChar1 >> m_BraceChar2 >> m_BraceChar3 >> m_BraceChar4
       >> m_BraceChar5 >> m_BraceChar6 >> m_BraceReplace1 >> m_BraceReplace2 >> m_nType;
    return in.status() == QDataStream::Ok;
}

// ---------------------------------------------------------------------------
// MTable
// ---------------------------------------------------------------------------
MTable::MTable(int rows, int cols)
{
    for (int i = 0; i < rows * cols; ++i)
        addBox(new MRow(new MI(QString())));
    m_rowSpace = -1;
    m_colWidth.resize(cols);
    m_rowHeight.resize(rows);
    m_rowAscent.resize(rows);
    m_cols = cols;
    m_rows = rows;
}

Box* MTable::cellAt(int row, int col)
{
    return boxAt(row * m_cols + col);
}

void MTable::layout(QPainter* painter)
{
    CompositeBox::layout(painter);
    if (m_rowSpace == -1) {
        QFont tf = Render::makeFont(QStringLiteral("Times New Roman"), fontSize(), false, false);
        QFontMetrics tfm(tf);
        const int scx = tfm.horizontalAdvance(QStringLiteral(" "));
        const int scy = tfm.height();
        Box* box = parent();
        Box* box1 = box ? box->parent() : nullptr;
        if (!box1 || box1->className() == QLatin1String("MRow")) {
            m_rowSpace = static_cast<int>(scy / 1.5);
            m_colSpace = scx * 2;
        } else {
            m_rowSpace = 1;
            m_colSpace = scx;
        }
    }
    if (m_colWidth.size() != m_cols) m_colWidth.resize(m_cols);
    if (m_rowHeight.size() != m_rows) m_rowHeight.resize(m_rows);
    if (m_rowAscent.size() != m_rows) m_rowAscent.resize(m_rows);

    QFont sf = Render::makeFont(QStringLiteral("Lucida Bright Math Symbol"), fontSize(), false, false);
    QFontMetrics sfm(sf);
    const int tmAscent = sfm.ascent();
    const int tmHeight = sfm.height();

    int hh = 0;
    for (int i = 0; i < m_rows; ++i) {
        int a = 0, d = 0;
        for (int j = 0; j < m_cols; ++j) {
            Box* box = cellAt(i, j);
            if (a < box->ascent()) a = box->ascent();
            if (d < box->descent()) d = box->descent();
        }
        m_rowAscent[i] = a;
        const int h = a + d;
        m_rowHeight[i] = h;
        hh += h + m_rowSpace;
    }
    hh -= m_rowSpace;
    int ww = 0;
    for (int j = 0; j < m_cols; ++j) {
        int w = 0;
        for (int i = 0; i < m_rows; ++i) {
            Box* box = cellAt(i, j);
            if (w < box->width()) w = box->width();
        }
        m_colWidth[j] = w;
        ww += w + m_colSpace;
    }
    ww -= m_colSpace;
    setHeight(hh);
    setWidth(ww);
    setAscent(hh / 2 + tmAscent - tmHeight / 2);
}

void MTable::draw(QPainter* painter)
{
    CompositeBox::draw(painter);
}

void MTable::setCoord(int cx, int cy)
{
    Box::setCoord(cx, cy);
    int y0 = cy;
    for (int i = 0; i < m_rows; ++i) {
        int x0 = cx;
        for (int j = 0; j < m_cols; ++j) {
            Box* box = cellAt(i, j);
            const int y = y0 + m_rowAscent[i] - box->ascent();
            const int x = x0 + (m_colWidth[j] - box->width()) / 2;
            box->setCoord(x, y);
            x0 += m_colWidth[j] + m_colSpace;
        }
        y0 += m_rowHeight[i] + m_rowSpace;
    }
}

QString MTable::toMathML(int level)
{
    const QString tab = indent(level);
    const QString stab = QStringLiteral("  ");
    QString st = tab + QStringLiteral("<mtable>") + kCrlf;
    for (int row = 0; row < m_rows; ++row) {
        st += tab + stab + QStringLiteral("<mtr>") + kCrlf;
        for (int col = 0; col < m_cols; ++col) {
            st += tab + stab + stab + QStringLiteral("<mtd>") + kCrlf;
            st += cellAt(row, col)->toMathML(level + 3) + kCrlf;
            st += tab + stab + stab + QStringLiteral("</mtd>") + kCrlf;
        }
        st += tab + stab + QStringLiteral("</mtr>") + kCrlf;
    }
    st += tab + QStringLiteral("</mtable>");
    return st;
}

void MTable::write(QDataStream& out) const
{
    CompositeBox::write(out);
    out << static_cast<qint32>(m_cols) << static_cast<qint32>(m_rows)
        << static_cast<qint32>(m_rowSpace) << static_cast<qint32>(m_colSpace);
}

bool MTable::read(QDataStream& in)
{
    if (!CompositeBox::read(in))
        return false;
    qint32 c = 0, r = 0, rs = -1, cs = 0;
    in >> c >> r >> rs >> cs;
    if (in.status() != QDataStream::Ok || c < 0 || r < 0 || c > 1000 || r > 1000)
        return false;
    m_cols = c;
    m_rows = r;
    m_rowSpace = rs;
    m_colSpace = cs;
    m_colWidth.resize(m_cols);
    m_rowHeight.resize(m_rows);
    m_rowAscent.resize(m_rows);
    return true;
}

// ---------------------------------------------------------------------------
// MOver
// ---------------------------------------------------------------------------
MOver::MOver(Box* box, int nType)
{
    addBox(box);
    m_nType = nType;
}

int MOver::penWidth() const
{
    int k = fontSize() / 12;
    return k == 0 ? 1 : k;
}

int MOver::gap() const
{
    int g = fontSize() / 6;
    return g == 0 ? 1 : g;
}

void MOver::layout(QPainter* painter)
{
    CompositeBox::layout(painter);
    Box* box = boxAt(0);
    const int k = penWidth();
    const int g = gap();
    setWidth(box->width());
    int e = g + k;
    if (m_nType >= 2)
        e += g + k;
    setHeight(box->height() + e);
    setAscent(box->ascent() + e);
}

void MOver::draw(QPainter* painter)
{
    CompositeBox::draw(painter);
    if (!painter)
        return;
    Box* box = boxAt(0);
    const int k = penWidth();
    const int g = gap();
    const int x = box->left();
    int y = box->top();
    const QColor cl = fgColor(this);
    painter->save();
    painter->setPen(Qt::NoPen);
    painter->setBrush(cl);
    if (m_nType <= 2)
        painter->drawRect(x, y - g - k, width(), k);
    if (m_nType == 2) {
        y -= g + k;
        painter->drawRect(x, y - g - k, width(), k);
    }
    if (m_nType == 3) {
        painter->drawRect(x, y - g - k, width() - 2 * g - k, k);
        QPolygon pt;
        pt << QPoint(x + width() - 3 * g - k, y - 2 * g - k)
           << QPoint(x + width(), y - g - k / 2)
           << QPoint(x + width() - 3 * g - k, y)
           << QPoint(x + width() - 2 * g - k, y - g - k / 2);
        painter->drawPolygon(pt);
    }
    if (m_nType == 4) {
        QPolygon p1;
        p1 << QPoint(x, y)
           << QPoint(x + width() / 2, top())
           << QPoint(x + width() / 2, top() + g);
        painter->drawPolygon(p1);
        QPolygon p2;
        p2 << QPoint(x + width(), y)
           << QPoint(x + width() / 2, top())
           << QPoint(x + width() / 2, top() + g);
        painter->drawPolygon(p2);
    }
    if (m_nType == 5) {
        const int gx = left();
        const int gy = top();
        const int x1 = gx, y1 = gy;
        const int x2 = x1 + width(), y2 = y1 + height();
        const int x3 = x2, y3 = y1 + g + 2 * k;
        const int x4 = gx, y4 = y3;
        Render::drawGdiChord(painter, x1, y1, x2, y2, x3, y3, x4, y4, cl);
        const QColor inner = isSelected() ? QColor(Qt::black) : QColor(Qt::white);
        const int ix1 = gx, iy1 = gy + k;
        const int ix2 = ix1 + width(), iy2 = iy1 + height() - k;
        const int ix3 = ix2, iy3 = iy1 + g + k;
        const int ix4 = gx, iy4 = iy3;
        Render::drawGdiChord(painter, ix1, iy1, ix2, iy2, ix3, iy3, ix4, iy4, inner);
    }
    painter->restore();
}

void MOver::setCoord(int cx, int cy)
{
    Box::setCoord(cx, cy);
    const int k = penWidth();
    const int g = gap();
    int e = g + k;
    if (m_nType >= 2)
        e += g + k;
    boxAt(0)->setCoord(cx, cy + e);
}

QString MOver::toMathML(int level)
{
    const QString tab = indent(level);
    if (m_nType == 1) {
        return tab + QStringLiteral("<mover accent=\"true\">") + kCrlf +
               boxAt(0)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("  ") +
               QStringLiteral("<mo stretchy=\"true\">&macr;</mo>") + kCrlf + tab +
               QStringLiteral("</mover>");
    }
    if (m_nType == 2) {
        return tab + QStringLiteral("<mover accent=\"true\">") + kCrlf + tab + QStringLiteral("  ") +
               QStringLiteral("<mover accent=\"true\">") + kCrlf +
               boxAt(0)->toMathML(level + 2) + kCrlf + tab + QStringLiteral("    ") +
               QStringLiteral("<mo stretchy=\"true\">&macr;</mo>") + kCrlf + tab +
               QStringLiteral("  </mover>") + kCrlf + tab + QStringLiteral("  ") +
               QStringLiteral("<mo stretchy=\"true\">&macr;</mo>") + kCrlf + tab +
               QStringLiteral("</mover>");
    }
    if (m_nType == 3) {
        return tab + QStringLiteral("<mover accent=\"true\">") + kCrlf +
               boxAt(0)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("  ") +
               QStringLiteral("<mo stretchy=\"true\">&xrarr;</mo>") + kCrlf + tab +
               QStringLiteral("</mover>");
    }
    if (m_nType == 4) {
        return tab + QStringLiteral("<mover accent=\"true\">") + kCrlf +
               boxAt(0)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("  ") +
               QStringLiteral("<mo stretchy=\"true\">&circ;</mo>") + kCrlf + tab +
               QStringLiteral("</mover>");
    }
    return tab + QStringLiteral("<mover accent=\"true\">") + kCrlf +
           boxAt(0)->toMathML(level + 1) + kCrlf + tab + QStringLiteral("  ") +
           QStringLiteral("<mo stretchy=\"true\">&frown;</mo>") + kCrlf + tab +
           QStringLiteral("</mover>");
}

void MOver::write(QDataStream& out) const
{
    CompositeBox::write(out);
    out << m_nType;
}

bool MOver::read(QDataStream& in)
{
    if (!CompositeBox::read(in))
        return false;
    in >> m_nType;
    return in.status() == QDataStream::Ok;
}

// ---------------------------------------------------------------------------
// Serialization helpers
// ---------------------------------------------------------------------------
QByteArray serializeBoxTree(const Box* box)
{
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_6_0);
    out.writeRawData("QMEQ", 4);
    out << static_cast<quint32>(1);
    if (box)
        writeNode(out, box);
    return data;
}

Box* deserializeBoxTree(const QByteArray& data)
{
    QDataStream in(data);
    in.setVersion(QDataStream::Qt_6_0);
    char magic[4];
    if (in.readRawData(magic, 4) != 4 || std::memcmp(magic, "QMEQ", 4) != 0)
        return nullptr;
    quint32 version = 0;
    in >> version;
    if (version != 1)
        return nullptr;
    Box* box = readNode(in);
    if (!box || in.status() != QDataStream::Ok) {
        delete box;
        return nullptr;
    }
    return box;
}

QByteArray serializeBoxHolder(const QVector<Box*>& boxes)
{
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_6_0);
    out.writeRawData("QMHD", 4);
    out << static_cast<quint32>(1);
    out << static_cast<qint32>(boxes.size());
    for (Box* box : boxes)
        writeNode(out, box);
    return data;
}

bool deserializeBoxHolder(const QByteArray& data, QVector<Box*>& boxes)
{
    boxes.clear();
    QDataStream in(data);
    in.setVersion(QDataStream::Qt_6_0);
    char magic[4];
    if (in.readRawData(magic, 4) != 4 || std::memcmp(magic, "QMHD", 4) != 0)
        return false;
    quint32 version = 0;
    in >> version;
    if (version != 1)
        return false;
    qint32 n = 0;
    in >> n;
    if (n < 0 || n > 100000)
        return false;
    for (int i = 0; i < n; ++i) {
        Box* b = readNode(in);
        if (!b) {
            for (Box* old : boxes)
                delete old;
            boxes.clear();
            return false;
        }
        boxes.append(b);
    }
    return in.status() == QDataStream::Ok;
}
