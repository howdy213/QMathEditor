#include "MathEditWidget.h"
#include "Parser.h"
#include "Render.h"

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTextStream>
#include <QTimer>
#include <QWheelEvent>
#include <cstring>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
constexpr int kBarSize = 16;
const char* kMimeMathEdit = "application/x-mathedit";
const char* kMimeWinMathEq = "application/x-qt-windows-mime;value=\"CF_MathEquation\"";
} // namespace

// ===========================================================================
// Cursor
// ===========================================================================
Cursor::Cursor(MathEditWidget* widget)
    : m_widget(widget)
{
}

int Cursor::index() const
{
    return m_current ? m_current->index() : -1;
}

Box* Cursor::parent() const
{
    return m_current ? m_current->parent() : nullptr;
}

bool Cursor::isTemplate() const
{
    return m_current && m_current->isTemplate();
}

int Cursor::childrenCount() const
{
    return m_current ? m_current->childrenCount() : 0;
}

QString Cursor::className() const
{
    return m_current ? m_current->className() : QString();
}

bool Cursor::moveLeft()
{
    Box* box = moveLeftBox(m_current);
    if (box) {
        m_current = box;
        return true;
    }
    return false;
}

bool Cursor::moveRight()
{
    Box* box = moveRightBox(m_current);
    if (box) {
        m_current = box;
        return true;
    }
    return false;
}

bool Cursor::moveUp()
{
    Box* box = moveUpBox(m_current);
    if (box) {
        m_current = box;
        return true;
    }
    return false;
}

bool Cursor::moveDown()
{
    Box* box = moveDownBox(m_current);
    if (box) {
        m_current = box;
        return true;
    }
    return false;
}

Box* Cursor::moveRightBox(Box* box)
{
    if (!box)
        return nullptr;
    Box* box1 = box->parent();
    if (!box1)
        return nullptr;
    const int k = box->index();
    if (k == 0 && !m_endBox) {
        if (box->childrenCount() == 0) {
            m_endBox = true;
            return box;
        }
        return moveRightInBox(box);
    }
    if (k == box1->childrenCount() - 1) {
        Box* box2 = box1->parent();
        if (!box2)
            return nullptr;
        if (box2->className() == QLatin1String("MRow"))
            return nullptr;
        const int l = box1->index();
        if (box2->childrenCount() == 3) {
            if (l == 0)
                return moveRightInBox(box2->boxAt(l + 1));
            return box2;
        }
        return box2;
    }
    if (k < box1->childrenCount() - 1)
        return moveRightInBox(box1->boxAt(k + 1));
    return nullptr;
}

Box* Cursor::moveLeftBox(Box* box)
{
    if (!box)
        return nullptr;
    Box* box1 = box->parent();
    if (!box1)
        return nullptr;
    const int k = box->index();
    if (k == 0) {
        if (!m_endBox || (box->isTemplate() && box->childrenCount() == 0)) {
            Box* box2 = box1->parent();
            if (!box2)
                return nullptr;
            if (box2->className() == QLatin1String("MRow"))
                return nullptr;
            const int l = box1->index();
            if (box2->childrenCount() == 3 && l == 2) {
                m_endBox = true;
                return moveLeftInBox(box2->boxAt(0));
            }
            const int l2 = box2->index();
            if (l2 == 0) {
                m_endBox = false;
                return box2;
            }
            Box* box3 = box2->parent();
            if (!box3)
                return nullptr;
            if (box3->className() != QLatin1String("MRow"))
                return nullptr;
            m_endBox = true;
            return box3->boxAt(l2 - 1);
        }
        if (box->childrenCount() == 0) {
            m_endBox = false;
            return box;
        }
        return moveLeftInBox(box);
    }
    if (box->childrenCount() == 0)
        return box1->boxAt(k - 1);
    return moveLeftInBox(box);
}

Box* Cursor::moveRightInBox(Box* box)
{
    if (!box)
        return nullptr;
    if (box->childrenCount() == 0) {
        if (box->index() == 0 && !box->isTemplate())
            m_endBox = false;
        else
            m_endBox = true;
        return box;
    }
    return moveRightInBox(box->boxAt(0));
}

Box* Cursor::moveLeftInBox(Box* box)
{
    if (!box)
        return nullptr;
    if (box->childrenCount() == 0) {
        m_endBox = true;
        return box;
    }
    return moveLeftInBox(box->boxAt(box->childrenCount() - 1));
}

Box* Cursor::moveUpBox(Box* box)
{
    if (!box)
        return nullptr;
    Box* box1 = box->parent();
    if (!box1)
        return nullptr;
    Box* box2 = box1->parent();
    if (!box2)
        return nullptr;
    if (box2->className() == QLatin1String("MRow"))
        return nullptr;
    const int k = box1->index();
    if (k > 0)
        return moveLeftInBox(box2->boxAt(k - 1));
    return moveUpBox(box2);
}

Box* Cursor::moveDownBox(Box* box)
{
    if (!box)
        return nullptr;
    Box* box1 = box->parent();
    if (!box1)
        return nullptr;
    Box* box2 = box1->parent();
    if (!box2)
        return nullptr;
    if (box2->className() == QLatin1String("MRow"))
        return nullptr;
    const int k = box1->index();
    if (k < box2->childrenCount() - 1)
        return moveRightInBox(box2->boxAt(k + 1));
    return moveDownBox(box2);
}

Box* Cursor::moveInBox(int cx, int cy, Box* box)
{
    if (!box)
        return nullptr;
    if (cx >= box->left() && cy >= box->top() &&
        cx <= box->left() + box->width() && cy <= box->top() + box->height()) {
        for (int i = box->childrenCount() - 1; i >= 0; --i) {
            Box* found = moveInBox(cx, cy, box->boxAt(i));
            if (found)
                return found;
        }
        if (box->className() != QLatin1String("MRow"))
            return box;
    }
    return nullptr;
}

void Cursor::moveInPoint(int cx, int cy)
{
    if (!m_root)
        return;
    if (cx < m_root->left()) cx = m_root->left();
    if (cx > m_root->left() + m_root->width()) cx = m_root->left() + m_root->width();
    if (cy < m_root->top()) cy = m_root->top();
    if (cy > m_root->top() + m_root->height()) cy = m_root->top() + m_root->height();
    Box* box = moveInBox(cx, cy, m_root);
    if (box) {
        if (box->index() == 0 && cx < box->left() + box->width() / 2 && !box->isTemplate())
            m_endBox = false;
        else
            m_endBox = true;
        m_current = box;
    }
}

QPoint Cursor::caretPos() const
{
    if (!m_current)
        return QPoint();
    Box* box = m_current->parent();
    if (!box)
        box = m_current;
    if (box->className() != QLatin1String("MRow"))
        box = m_current;
    const int x = m_endBox ? (m_current->left() + m_current->width()) : m_current->left();
    return QPoint(x, box->top());
}

int Cursor::caretHeight() const
{
    if (!m_current)
        return 0;
    Box* box = m_current->parent();
    if (!box)
        box = m_current;
    if (box->className() != QLatin1String("MRow"))
        box = m_current;
    return box->height();
}

void Cursor::showCaret()
{
    if (m_widget)
        m_widget->showCaret();
}

void Cursor::hideCaret()
{
    if (m_widget)
        m_widget->hideCaret();
}

void Cursor::destroyCaret()
{
    if (m_widget)
        m_widget->destroyCaret();
}

// ===========================================================================
// MathEditWidget
// ===========================================================================
MathEditWidget::MathEditWidget(QWidget* parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setMinimumSize(120, 80);

    initOrigins();

    m_math = new MRow(new MI(QString()));
    m_cursor = new Cursor(this);
    m_cursor->setRoot(m_math);
    m_cursor->setBox(m_math->boxAt(0));

    m_baseFontSize = 12;
    m_math->setFontSize(m_baseFontSize);
    m_bCanAdd = true;
    m_copyMathML = true;
    m_copyImage = true;

    m_hbar = new QScrollBar(Qt::Horizontal, this);
    m_vbar = new QScrollBar(Qt::Vertical, this);
    m_hbar->hide();
    m_vbar->hide();
    m_hbar->setSingleStep(16);
    m_vbar->setSingleStep(16);
    connect(m_hbar, &QScrollBar::valueChanged, this, [this](int) { update(); });
    connect(m_vbar, &QScrollBar::valueChanged, this, [this](int) { update(); });

    m_caretTimer = new QTimer(this);
    m_caretTimer->setInterval(530);
    connect(m_caretTimer, &QTimer::timeout, this, [this]() {
        m_caretOn = !m_caretOn;
        update();
    });

    loadEntities();
}

MathEditWidget::~MathEditWidget()
{
    delete m_math;
    delete m_cursor;
    m_math = nullptr;
    m_cursor = nullptr;
}

void MathEditWidget::destroyMath()
{
    if (m_math)
        delete m_math;
    if (m_cursor)
        delete m_cursor;
    m_math = nullptr;
    m_cursor = nullptr;
}

void MathEditWidget::initOrigins()
{
    struct Def { const char* name; const char* mathml; const char* latex; bool op; };
    static const Def defs[] = {
        {"`", "&grave;", "grave", true},
        {"~", "~", "~", true},
        {"!", "!", "!", true},
        {"@", "&commat;", "commat", true},
        {"#", "&num;", "num", true},
        {"$", "$", "$", false},
        {"%", "%", "%", true},
        {"^", "&circ;", "circ", true},
        {"&", "&amp;", "amp", true},
        {"(", "(", "(", true},
        {")", ")", ")", true},
        {"_", "&lowbar;", "lowbar", true},
        {"[", "[", "[", true},
        {"{", "{", "{", true},
        {"]", "]", "]", true},
        {"}", "}", "}", true},
        {":", ":", ":", true},
        {";", ";", ";", true},
        {"'", "&apos;", "apos", true},
        {"\"", "&quot;", "quot", true},
        {",", ",", ",", true},
        {".", ".", ".", true},
        {"/", "&sol;", "sol", true},
        {"?", "?", "?", true},
        {"\\", "&bsol;", "bsol", true},
        {"|", "&verbar;", "verbar", true},
    };
    m_origins.clear();
    for (const Def& d : defs) {
        Origin o;
        o.name = QString::fromLatin1(d.name);
        o.mathml = QString::fromLatin1(d.mathml);
        o.latex = QString::fromLatin1(d.latex);
        o.isOperator = d.op;
        m_origins.append(o);
    }
}

void MathEditWidget::loadEntities()
{
    QFile file(QStringLiteral(":/Entity.txt"));
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, QString(), QStringLiteral("Could not open entity list file"));
        return;
    }
    QTextStream ts(&file);
    while (!ts.atEnd()) {
        QString st = ts.readLine();
        if (st.endsWith(QLatin1Char('\r')))
            st.chop(1);
        if (st.isEmpty())
            break;
        if (!st.endsWith(QLatin1Char('\t')))
            st += QLatin1Char('\t');
        const QStringList tokens = st.split(QLatin1Char('\t'));
        QStringList t = tokens;
        while (t.size() < 7)
            t.append(QString());
        const QString hex = t[3].right(2);
        bool ok = false;
        const int code = hex.toInt(&ok, 16);
        addMathEntity(t[0], t[2], t[4], t[5], t[6].toInt() != 0,
                      t[1].toInt() != 0, static_cast<quint8>(ok ? code : 0));
    }
}

void MathEditWidget::addMathEntity(const QString& entity, const QString& fontname,
                                   const QString& mathmlname, const QString& latexname,
                                   bool inverted, bool isOperator, quint8 code)
{
    MathEntity me;
    me.inverted = inverted;
    me.charCode = code;
    me.entityName = entity;
    me.fontName = fontname;
    me.latexName = latexname;
    me.mathmlName = mathmlname;
    me.isOperator = isOperator;
    m_entities.add(me);
}

MathEntity MathEditWidget::getEntityInfo(const QString& entity) const
{
    return m_entities.info(entity);
}

Box* MathEditWidget::insertEntity(const QString& name)
{
    const MathEntity me = getEntityInfo(name);
    if (me.charCode > 0)
        return new Entity(me.charCode, me.fontName, me.entityName,
                          me.mathmlName, me.latexName, me.isOperator, me.inverted);
    return nullptr;
}

void MathEditWidget::insertSpecialElement(const QString& name)
{
    if (!m_bCanAdd)
        return;
    Box* box = insertEntity(name);
    if (!box)
        return;
    insertBox(box);
    redraw();
}

void MathEditWidget::setCopyOption(bool mathml, bool image)
{
    m_copyMathML = mathml;
    m_copyImage = image;
}

int MathEditWidget::scrollX() const
{
    return m_hbar ? m_hbar->value() : 0;
}

int MathEditWidget::scrollY() const
{
    return m_vbar ? m_vbar->value() : 0;
}

QRect MathEditWidget::contentRect() const
{
    QRect r = rect();
    if (m_scrollEnabled) {
        r.setWidth(qMax(0, r.width() - kBarSize));
        r.setHeight(qMax(0, r.height() - kBarSize));
    }
    return r;
}

void MathEditWidget::ensureLayout()
{
    if (!m_math)
        return;
    m_math->layout(nullptr);
    m_math->setCoord(m_leftMargin, m_topMargin);
}

void MathEditWidget::enableScrollBars()
{
    m_scrollEnabled = true;
    m_hbar->show();
    m_vbar->show();
    const int w = width(), h = height();
    m_vbar->setGeometry(w - kBarSize, 0, kBarSize, qMax(0, h - kBarSize));
    m_hbar->setGeometry(0, h - kBarSize, qMax(0, w - kBarSize), kBarSize);
    resetScrollBar();
    update();
}

void MathEditWidget::resetScrollBar()
{
    if (!m_scrollEnabled || !m_math)
        return;
    ensureLayout();
    QRect rc1 = contentRect();
    rc1.adjust(m_leftMargin, m_topMargin, -m_leftMargin, -m_topMargin);
    if (rc1.width() <= 0 || rc1.height() <= 0)
        return;
    const QRect rc2 = m_math->rect();

    {
        QSignalBlocker blocker(m_hbar);
        if (rc2.width() < rc1.width()) {
            m_hbar->setEnabled(false);
            m_hbar->setPageStep(qMax(1, rc1.width()));
            m_hbar->setRange(0, 0);
            m_hbar->setValue(0);
        } else {
            m_hbar->setEnabled(true);
            m_hbar->setPageStep(qMax(1, rc1.width()));
            const int maxVal = qMax(0, rc2.width() + rc1.width() / 3 - rc1.width());
            m_hbar->setRange(0, maxVal);
            if (m_hbar->value() > maxVal)
                m_hbar->setValue(maxVal);
        }
    }
    {
        QSignalBlocker blocker(m_vbar);
        if (rc2.height() < rc1.height()) {
            m_vbar->setEnabled(false);
            m_vbar->setPageStep(qMax(1, rc1.height()));
            m_vbar->setRange(0, 0);
            m_vbar->setValue(0);
        } else {
            m_vbar->setEnabled(true);
            m_vbar->setPageStep(qMax(1, rc1.height()));
            const int maxVal = qMax(0, rc2.height() + rc1.height() / 3 - rc1.height());
            m_vbar->setRange(0, maxVal);
            if (m_vbar->value() > maxVal)
                m_vbar->setValue(maxVal);
        }
    }
    update();
}

void MathEditWidget::checkCaretVisible()
{
    if (!m_cursor || !m_cursor->box() || !m_math)
        return;
    if (!m_scrollEnabled)
        return;
    ensureLayout();
    Box* box = m_cursor->box();
    const int cy = box->top() + box->height();
    const int cx = m_cursor->isEndBox() ? (box->left() + box->width()) : box->left();
    QRect rc = contentRect();
    rc.adjust(m_leftMargin, m_topMargin, -m_leftMargin, -m_topMargin);
    if (rc.width() <= 0 || rc.height() <= 0)
        return;
    const QPoint pt(cx - scrollX(), cy - scrollY());
    if (!rc.contains(pt)) {
        const int hpos = (cx >= rc.width() / 3) ? (cx - rc.width() / 3) : 0;
        const int vpos = (cy >= rc.height() / 3) ? (cy - rc.height() / 3) : 0;
        const QSignalBlocker b1(m_hbar);
        const QSignalBlocker b2(m_vbar);
        m_hbar->setValue(qBound(0, hpos, m_hbar->maximum()));
        m_vbar->setValue(qBound(0, vpos, m_vbar->maximum()));
        update();
    }
}

void MathEditWidget::redraw(bool resetScroll)
{
    update();
    if (resetScroll)
        resetScrollBar();
    checkCaretVisible();
}

void MathEditWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    if (!m_math)
        return;
    const QRect content = contentRect();
    p.save();
    p.setClipRect(content);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.translate(-scrollX(), -scrollY());
    drawMath(&p);
    p.restore();

    if (hasFocus() && !(m_startBox && m_endBox) && m_caretShown && m_caretOn && m_cursor && m_cursor->box()) {
        const QPoint cp = m_cursor->caretPos();
        const int h = m_cursor->caretHeight();
        if (h > 0) {
            const int x = cp.x() - scrollX();
            const int y = cp.y() - scrollY();
            p.save();
            p.setPen(QPen(Qt::black, 1));
            p.drawLine(x, y, x, y + h - 1);
            p.restore();
        }
    }

    p.setPen(QColor(128, 128, 128));
    p.setBrush(Qt::NoBrush);
    p.drawRect(rect().adjusted(0, 0, -1, -1));
}

void MathEditWidget::drawMath(QPainter* painter)
{
    if (!m_math)
        return;
    painter->setBrush(Qt::NoBrush);
    m_math->layout(painter);
    m_math->setCoord(m_leftMargin, m_topMargin);
    if (m_math->width() >= 5000 || m_math->height() >= 5000)
        m_bCanAdd = false;
    else
        m_bCanAdd = true;

    if (m_startBox && m_endBox) {
        Box* box = m_startBox->parent();
        if (box) {
            const int x = m_startBox->left();
            const int y = box->top();
            const int cy = box->height();
            int cx = 0;
            for (int i = m_startBox->index(); i <= m_endBox->index(); ++i) {
                Box* b = box->boxAt(i);
                if (b)
                    cx += b->width();
            }
            painter->fillRect(x, y, cx, cy, Qt::black);
        }
    }
    m_math->draw(painter);
}

void MathEditWidget::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (m_scrollEnabled) {
        const int w = width(), h = height();
        m_vbar->setGeometry(w - kBarSize, 0, kBarSize, qMax(0, h - kBarSize));
        m_hbar->setGeometry(0, h - kBarSize, qMax(0, w - kBarSize), kBarSize);
        resetScrollBar();
    }
}

void MathEditWidget::focusInEvent(QFocusEvent* event)
{
    QWidget::focusInEvent(event);
    if (m_cursor && !m_startBox && !m_endBox)
        showCaret();
}

void MathEditWidget::focusOutEvent(QFocusEvent* event)
{
    QWidget::focusOutEvent(event);
    if (m_cursor)
        m_cursor->destroyCaret();
}

void MathEditWidget::showCaret()
{
    if (!hasFocus())
        return;
    if (!m_cursor || !m_cursor->box() || m_cursor->caretHeight() == 0)
        return;
    m_caretShown = true;
    m_caretOn = true;
    if (m_caretTimer && !m_caretTimer->isActive())
        m_caretTimer->start();
    update();
}

void MathEditWidget::hideCaret()
{
    m_caretShown = false;
    if (m_caretTimer)
        m_caretTimer->stop();
    update();
}

void MathEditWidget::destroyCaret()
{
    hideCaret();
}

void MathEditWidget::mousePressEvent(QMouseEvent* event)
{
    setFocus();
    if (m_startBox && m_endBox)
        clearSelection();
    if (m_cursor) {
        const QPoint pos = event->position().toPoint();
        m_cursor->moveInPoint(pos.x() + scrollX(), pos.y() + scrollY());
        m_cursor->showCaret();
    }
    update();
}

void MathEditWidget::wheelEvent(QWheelEvent* event)
{
    if (!m_scrollEnabled) {
        QWidget::wheelEvent(event);
        return;
    }
    const int delta = event->angleDelta().y();
    const int step = delta != 0 ? -delta / 120 * 24 : 0;
    if (step != 0 && m_vbar->isEnabled())
        m_vbar->setValue(m_vbar->value() + step);
    if (event->modifiers() & Qt::ShiftModifier && m_hbar->isEnabled())
        m_hbar->setValue(m_hbar->value() + step);
    event->accept();
}

void MathEditWidget::keyPressEvent(QKeyEvent* event)
{
    const int key = event->key();
    const bool ctrl = event->modifiers() & Qt::ControlModifier;
    const bool sh = event->modifiers() & Qt::ShiftModifier;

    if (key == Qt::Key_Tab || key == Qt::Key_Backtab || key == Qt::Key_Return ||
        key == Qt::Key_Enter || key == Qt::Key_Escape) {
        QWidget::keyPressEvent(event);
        return;
    }
    if (key == Qt::Key_Backspace) {
        processBackSpaceKey();
        redraw(false);
        event->accept();
        return;
    }

    switch (key) {
    case Qt::Key_C:
        if (ctrl && !sh) {
            copyToClipboard();
            event->accept();
            return;
        }
        break;
    case Qt::Key_V:
        if (ctrl && !sh) {
            pasteFromClipboard();
            event->accept();
            return;
        }
        break;
    case Qt::Key_X:
        if (ctrl && !sh) {
            cutToClipboard();
            event->accept();
            return;
        }
        break;
    case Qt::Key_A:
        if (ctrl && !sh) {
            if (m_math && m_math->childrenCount() > 0 &&
                !(m_startBox == m_math->boxAt(0) && m_endBox == m_math->boxAt(m_math->childrenCount() - 1))) {
                m_startBox = m_math->boxAt(0);
                m_endBox = m_math->boxAt(m_math->childrenCount() - 1);
                for (int i = 0; i < m_math->childrenCount(); ++i)
                    m_math->boxAt(i)->setSelect(true);
                m_cursor->setBox(m_endBox);
                m_cursor->setEndBox(true);
                m_cursor->destroyCaret();
                update();
            }
            event->accept();
            return;
        }
        break;
    case Qt::Key_Right:
        processRIGHTkey(sh);
        checkCaretVisible();
        update();
        event->accept();
        return;
    case Qt::Key_Left:
        processLEFTkey(sh);
        checkCaretVisible();
        update();
        event->accept();
        return;
    case Qt::Key_Up:
        clearSelection();
        m_cursor->moveUp();
        m_cursor->showCaret();
        checkCaretVisible();
        update();
        event->accept();
        return;
    case Qt::Key_Down:
        clearSelection();
        m_cursor->moveDown();
        m_cursor->showCaret();
        checkCaretVisible();
        update();
        event->accept();
        return;
    case Qt::Key_Delete:
        processDelKey();
        update();
        event->accept();
        return;
    case Qt::Key_Home:
        processHOMEkey(sh);
        update();
        event->accept();
        return;
    case Qt::Key_End:
        processENDkey(sh);
        update();
        event->accept();
        return;
    default:
        break;
    }

    if (ctrl) {
        processShortCut(static_cast<uint>(key));
        event->accept();
        return;
    }
    if (event->modifiers() & Qt::AltModifier) {
        event->ignore();
        return;
    }
    const QString text = event->text();
    if (!text.isEmpty()) {
        for (QChar ch : text) {
            if (ch.unicode() >= 32 && ch.unicode() != 127)
                onChar(ch.unicode());
        }
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

int MathEditWidget::findOriginalChar(const QString& st) const
{
    for (int i = 0; i < m_origins.size(); ++i) {
        if (m_origins[i].name == st)
            return i;
    }
    return -1;
}

void MathEditWidget::onChar(uint nChar)
{
    if (nChar != 8 && !m_bCanAdd) {
        QMessageBox::information(this, QString(),
                                 QStringLiteral("The mathematical formula's dimentions have excessed the limitation\nPlease remove at least an item"));
        return;
    }
    Box* box = nullptr;
    const QChar qc(static_cast<ushort>(nChar));
    if (nChar >= '0' && nChar <= '9') {
        box = new MN(QString(qc));
    } else if (nChar == '+') {
        box = new MO(QStringLiteral("+"));
    } else if (nChar == '-') {
        box = new MO(QStringLiteral("-"), QStringLiteral("&minus;"));
    } else if (nChar == '*') {
        box = new MO(QStringLiteral("*"), QStringLiteral("&times;"));
    } else if (nChar == '=') {
        box = new MO(QStringLiteral("="));
    } else if (nChar == '<') {
        box = new MO(QStringLiteral("<"));
    } else if (nChar == '>') {
        box = new MO(QStringLiteral(">"));
    } else if (nChar == 32 || (nChar >= 'a' && nChar <= 'z') || (nChar >= 'A' && nChar <= 'Z')) {
        box = new MI(QString(qc));
    } else {
        const int k = findOriginalChar(QString(qc));
        if (k >= 0) {
            if (m_origins[k].isOperator)
                box = new MO(QString(qc), m_origins[k].mathml, m_origins[k].latex);
            else
                box = new MI(QString(qc));
        }
    }
    if (box) {
        deleteSelection();
        insertBox(box);
    }
    redraw();
}

void MathEditWidget::clearSelection()
{
    if (m_startBox && m_endBox) {
        Box* box = m_startBox->parent();
        if (box) {
            const int s = m_startBox->index();
            const int e = m_endBox->index();
            for (int i = s; i <= e; ++i) {
                Box* b = box->boxAt(i);
                if (b)
                    selectBox(b, false);
            }
        }
        m_startBox = nullptr;
        m_endBox = nullptr;
    }
}

int MathEditWidget::deleteSelection()
{
    int k = -1;
    if (m_startBox && m_endBox) {
        k = m_startBox->index();
        Box* box = m_startBox->parent();
        if (box) {
            const int e = m_endBox->index();
            const int count = e - k + 1;
            for (int i = 0; i < count; ++i)
                box->deleteBox(k);
            m_startBox = nullptr;
            m_endBox = nullptr;
            if (box->childrenCount() == 0)
                box->addBox(new MI(QString()));
            if (k > 0) {
                m_cursor->setBox(box->boxAt(k - 1));
                m_cursor->setEndBox(true);
            } else {
                m_cursor->setBox(box->boxAt(k));
                m_cursor->setEndBox(false);
            }
            if (box->isTemplate())
                m_cursor->setEndBox(true);
        } else {
            m_startBox = nullptr;
            m_endBox = nullptr;
        }
    }
    return k;
}

void MathEditWidget::insertBox(Box* box)
{
    if (!box)
        return;
    if (m_startBox && m_endBox && box->childrenCount() > 0) {
        Box* box1 = box->boxAt(0);
        Box* box2 = m_startBox->parent();
        if (!box1 || !box2)
            return;
        const int k = m_startBox->index();
        const int l = m_endBox->index();
        Box* box3 = box2->removeBox(k);
        box1->setBox(0, box3);
        int i = k;
        int j = l - i;
        while (j > 0) {
            Box* moved = box2->removeBox(i);
            box1->addBox(moved);
            --j;
        }
        if (box2->childrenCount() == 0)
            box2->addBox(new MI(QString()));
        if (!box2->isTemplate())
            box2->insertBox(k, box);
        else
            box2->setBox(k, box);
        return;
    }
    Box* box1 = m_cursor->parent();
    const int k = m_cursor->index();
    const bool flag = m_cursor->isEndBox();
    if (!box1)
        return;
    if (m_cursor->isTemplate() && m_cursor->childrenCount() == 0) {
        box1->setBox(k, box);
    } else if (flag) {
        box1->insertBox(k + 1, box);
    } else {
        box1->insertBox(k, box);
        m_cursor->setEndBox(true);
    }
    m_cursor->setBox(box);
    if (box->childrenCount() > 0)
        m_cursor->moveLeft();
}

void MathEditWidget::selectBox(Box* box, bool b)
{
    if (!box)
        return;
    box->setSelect(b);
    update();
}

void MathEditWidget::setCursor(Box* box, bool bEndBox)
{
    m_cursor->setBox(box);
    m_cursor->setEndBox(bEndBox);
}

void MathEditWidget::setBaseFontSize(int n)
{
    m_baseFontSize = n;
    if (m_math)
        m_math->setFontSize(n);
    redraw();
}

void MathEditWidget::processDelKey()
{
    if (deleteSelection() >= 0) {
        redraw(false);
        return;
    }
    const int k = m_cursor->index();
    Box* box = m_cursor->box();
    Box* box1 = m_cursor->parent();
    if (!box || !box1)
        return;
    if (k == 0 && !m_cursor->isEndBox()) {
        if (box1->childrenCount() > 1 || box->isTemplate()) {
            box1->deleteBox(k);
            if (box1->childrenCount() > 0) {
                m_cursor->setBox(box1->boxAt(k));
            } else {
                box1->addBox(new MI(QString()));
                m_cursor->setBox(box1->boxAt(0));
                m_cursor->setEndBox(true);
            }
            redraw(false);
            return;
        } else if (box->childrenCount() == 0) {
            box->setTemplate(true);
            m_cursor->setEndBox(true);
            redraw(false);
            return;
        } else {
            m_startBox = m_cursor->box();
            m_endBox = m_startBox;
            m_cursor->hideCaret();
            selectBox(m_startBox, true);
            return;
        }
    } else {
        if (k == box1->childrenCount() - 1)
            return;
        Box* next = box1->boxAt(k + 1);
        if (!next)
            return;
        if (next->childrenCount() == 0 || next->isTemplate()) {
            box1->deleteBox(k + 1);
            redraw(false);
            return;
        } else {
            m_cursor->hideCaret();
            m_cursor->setBox(next);
            m_startBox = m_cursor->box();
            m_endBox = m_startBox;
            selectBox(m_startBox, true);
            return;
        }
    }
}

void MathEditWidget::processBackSpaceKey()
{
    int k = deleteSelection();
    if (k >= 0)
        return;
    k = m_cursor->index();
    Box* box1 = m_cursor->parent();
    Box* box = m_cursor->box();
    if (!box || !box1)
        return;
    if (k > 0) {
        if (box->childrenCount() == 0) {
            box1->deleteBox(k);
            m_cursor->setBox(box1->boxAt(k - 1));
            m_cursor->setEndBox(true);
        } else {
            m_startBox = m_cursor->box();
            m_endBox = m_startBox;
            m_cursor->hideCaret();
            selectBox(m_startBox, true);
            return;
        }
    } else {
        if (m_cursor->isEndBox()) {
            if (box1->childrenCount() > 1) {
                if (box->childrenCount() == 0) {
                    box1->deleteBox(k);
                    m_cursor->setBox(box1->boxAt(k));
                    m_cursor->setEndBox(false);
                } else {
                    m_startBox = m_cursor->box();
                    m_endBox = m_startBox;
                    m_cursor->hideCaret();
                    selectBox(m_startBox, true);
                    return;
                }
            } else {
                if (box->childrenCount() == 0) {
                    if (!box->isTemplate()) {
                        box->setTemplate(true);
                        return;
                    } else if (m_cursor->moveLeft()) {
                        m_cursor->showCaret();
                    }
                } else {
                    m_cursor->hideCaret();
                    m_startBox = box;
                    m_endBox = box;
                    selectBox(box, true);
                    return;
                }
            }
        } else {
            if (m_cursor->moveLeft())
                m_cursor->showCaret();
        }
    }
}

void MathEditWidget::processHOMEkey(bool sh)
{
    Box* box = m_cursor->parent();
    if (!box)
        return;
    int k;
    if (!sh && m_startBox && m_endBox) {
        m_cursor->setEndBox(false);
        m_cursor->setBox(m_startBox);
        clearSelection();
        m_cursor->showCaret();
    } else if (sh) {
        if (!m_endBox) {
            if (m_cursor->isEndBox()) {
                m_endBox = m_cursor->box();
            } else {
                k = m_cursor->box()->index();
                if (k == 0)
                    return;
                m_endBox = box->boxAt(k - 1);
            }
        }
        if (!m_startBox)
            k = m_endBox->index();
        else
            k = m_startBox->index();
        for (int i = k; i >= 0; --i) {
            m_startBox = box->boxAt(i);
            selectBox(m_startBox, true);
        }
        m_cursor->setBox(box->boxAt(0));
        m_cursor->setEndBox(false);
        m_cursor->destroyCaret();
    } else {
        m_cursor->setBox(box->boxAt(0));
        m_cursor->setEndBox(false);
        m_cursor->showCaret();
    }
    checkCaretVisible();
}

void MathEditWidget::processENDkey(bool sh)
{
    Box* box = m_cursor->parent();
    if (!box)
        return;
    int k;
    if (!sh && m_startBox && m_endBox) {
        m_cursor->setEndBox(true);
        m_cursor->setBox(m_endBox);
        clearSelection();
        m_cursor->showCaret();
    } else if (sh) {
        if (!m_startBox) {
            if (!m_cursor->isEndBox()) {
                m_startBox = m_cursor->box();
            } else {
                k = m_cursor->box()->index();
                if (k == box->childrenCount() - 1)
                    return;
                m_startBox = box->boxAt(k + 1);
            }
        }
        if (!m_endBox)
            k = m_startBox->index();
        else
            k = m_endBox->index();
        for (int i = k; i < box->childrenCount(); ++i) {
            m_endBox = box->boxAt(i);
            selectBox(m_endBox, true);
        }
        m_cursor->setBox(box->boxAt(box->childrenCount() - 1));
        m_cursor->setEndBox(true);
        m_cursor->destroyCaret();
    } else {
        m_cursor->setBox(box->boxAt(box->childrenCount() - 1));
        m_cursor->setEndBox(true);
        m_cursor->showCaret();
    }
    checkCaretVisible();
}

void MathEditWidget::processLEFTkey(bool sh)
{
    int k;
    Box* box;
    Box* box1;
    if (!sh && m_startBox && m_endBox) {
        if (m_startBox->index() == 0) {
            m_cursor->setEndBox(false);
            m_cursor->setBox(m_startBox);
        } else {
            m_cursor->setEndBox(true);
            m_cursor->setBox(m_startBox->parent()->boxAt(m_startBox->index() - 1));
        }
        clearSelection();
        m_cursor->showCaret();
    } else if (!sh) {
        if (m_cursor->moveLeft())
            m_cursor->showCaret();
    } else {
        k = m_cursor->index();
        box = m_cursor->parent();
        if (!box)
            return;
        if (m_startBox && m_endBox) {
            if (m_startBox->index() < m_endBox->index()) {
                if (m_endBox->index() == k) {
                    selectBox(m_endBox, false);
                    box1 = m_endBox->parent();
                    m_endBox = box1->boxAt(k - 1);
                    m_cursor->setBox(m_endBox);
                    return;
                }
            }
        }
        if (k == 0 && !m_cursor->isEndBox()) {
            box1 = box->parent();
            if (!box1)
                return;
            if (box1->className() == QLatin1String("MRow"))
                return;
            m_endBox = box1;
            m_startBox = box1;
            if (box1->index() > 0) {
                m_cursor->setBox(box1->parent()->boxAt(box1->index() - 1));
                m_cursor->setEndBox(true);
            } else {
                m_cursor->setEndBox(false);
            }
        } else if (k >= 0) {
            if (!m_endBox)
                m_endBox = m_cursor->box();
            m_startBox = m_cursor->box();
            if (k > 0) {
                m_cursor->setBox(box->boxAt(k - 1));
                m_cursor->setEndBox(true);
            } else {
                m_cursor->setEndBox(false);
            }
        }
        m_cursor->destroyCaret();
        selectBox(m_startBox, true);
        return;
    }
}

void MathEditWidget::processRIGHTkey(bool sh)
{
    int k;
    Box* box;
    Box* box1;
    if (!sh && m_startBox && m_endBox) {
        m_cursor->setEndBox(true);
        m_cursor->setBox(m_endBox);
        clearSelection();
        m_cursor->showCaret();
    } else if (!sh) {
        if (m_cursor->moveRight())
            m_cursor->showCaret();
    } else {
        k = m_cursor->index();
        box = m_cursor->parent();
        if (!box)
            return;
        if (k == box->childrenCount() - 1 && m_cursor->isEndBox()) {
            box1 = box->parent();
            if (!box1)
                return;
            if (box1->className() == QLatin1String("Mrow"))
                return;
            m_startBox = box1;
            m_endBox = box1;
        } else if (k <= box->childrenCount() - 1) {
            if (m_startBox && m_endBox) {
                if (m_startBox->index() < m_endBox->index()) {
                    if (k < m_startBox->index() || (k == 0 && k == m_startBox->index())) {
                        selectBox(m_startBox, false);
                        m_cursor->setBox(m_startBox);
                        m_cursor->setEndBox(true);
                        box1 = m_startBox->parent();
                        m_startBox = box1->boxAt(m_startBox->index() + 1);
                        return;
                    }
                }
            }
            if (k == 0 && !m_cursor->isEndBox()) {
                if (!m_startBox)
                    m_startBox = box->boxAt(k);
                m_endBox = box->boxAt(k);
            } else {
                if (k + 1 < box->childrenCount()) {
                    if (!m_startBox)
                        m_startBox = box->boxAt(k + 1);
                    m_endBox = box->boxAt(k + 1);
                } else {
                    if (!m_startBox)
                        m_startBox = box->boxAt(k);
                    m_endBox = box->boxAt(k);
                }
            }
        }
        m_cursor->setBox(m_endBox);
        m_cursor->setEndBox(true);
        m_cursor->destroyCaret();
        selectBox(m_endBox, true);
    }
}

void MathEditWidget::processShortCut(uint nChar)
{
    Box* newBox = nullptr;
    switch (nChar) {
    case 0x46: // F - fraction
        newBox = new MFrac(new MRow(), new MRow(new MI(QString())));
        break;
    case 0x52: // R - root
        newBox = new MRoot(new MRow());
        break;
    case 0x4C: // L - lower script
        newBox = new MSubSup(new MRow(), new MRow(new MI(QString())), nullptr);
        break;
    case 0x55: // U - upper script
        newBox = new MSubSup(new MRow(), nullptr, new MRow(new MI(QString())));
        break;
    default:
        break;
    }
    if (!newBox)
        return;
    Box* box = newBox->boxAt(0);
    Box* box1 = m_cursor->parent();
    if (!box1) {
        delete newBox;
        return;
    }
    int k = 0;
    if (m_startBox && m_endBox) {
        k = m_startBox->index();
        const int l = m_endBox->index();
        for (int i = k; i <= l; ++i) {
            Box* box2 = box1->removeBox(k);
            if (box2)
                box2->setSelect(false);
            box->addBox(box2);
        }
        m_startBox = nullptr;
        m_endBox = nullptr;
    } else {
        k = m_cursor->index();
        Box* box2 = box1->removeBox(k);
        box->addBox(box2);
    }
    if (k >= 0)
        box1->insertBox(k, newBox);
    else if (m_cursor->isEndBox())
        box1->insertBox(m_cursor->index() + 1, newBox);
    else
        box1->insertBox(m_cursor->index(), newBox);
    if (newBox->childrenCount() == 1)
        m_cursor->setBox(newBox->boxAt(0)->boxAt(0));
    else
        m_cursor->setBox(newBox->boxAt(1)->boxAt(0));
    m_cursor->setEndBox(true);
    redraw();
}

Box* MathEditWidget::insertRoot(int more)
{
    if (more == 1)
        return new MRoot(new MRow(new MI(QString())));
    return new MRoot(new MRow(new MI(QString())), new MRow(new MI(QString())));
}

Box* MathEditWidget::insertUnderOver(int nType)
{
    Box* box1 = new MRow(new MI(QString()));
    Box* box2 = nullptr;
    Box* box3 = nullptr;
    if (nType == 2) {
        box2 = new MRow(new MI(QString()));
        box3 = new MRow(new MI(QString()));
    } else if (nType == 0) {
        box2 = new MRow(new MI(QString()));
    } else {
        box3 = new MRow(new MI(QString()));
    }
    return new MUnderOver(box1, box2, box3);
}

Box* MathEditWidget::insertSum(int more, quint8 ch)
{
    Box* box1 = new MRow(new MI(QString()));
    Box* box2 = nullptr;
    Box* box3 = nullptr;
    if (more == 0) {
        box2 = new MRow(new MI(QString()));
        box3 = new MRow(new MI(QString()));
    }
    if (more == 1)
        box2 = new MRow(new MI(QString()));
    if (more == 2)
        box3 = new MRow(new MI(QString()));
    return new MSymbol(box1, box2, box3, ch);
}

void MathEditWidget::insertElement(const QString& id, int more)
{
    if (!m_bCanAdd)
        return;
    if (id == QLatin1String("MFrac")) {
        insertBox(new MFrac(new MRow(new MI(QString())), new MRow(new MI(QString()))));
    }
    if (id == QLatin1String("MRoot")) {
        insertBox(insertRoot(more));
    }
    if (id == QLatin1String("MSub")) {
        insertBox(new MSubSup(new MRow(new MI(QString())), new MRow(new MI(QString())), nullptr));
    }
    if (id == QLatin1String("MSup")) {
        insertBox(new MSubSup(new MRow(new MI(QString())), nullptr, new MRow(new MI(QString()))));
    }
    if (id == QLatin1String("MSubSup")) {
        insertBox(new MSubSup(new MRow(new MI(QString())), new MRow(new MI(QString())),
                              new MRow(new MI(QString()))));
    }
    if (id == QLatin1String("MUnderOver")) {
        insertBox(insertUnderOver(more - 6));
    }
    if (id == QLatin1String("MOver")) {
        insertBox(new MOver(new MRow(new MI(QString())), more + 1));
    }
    if (id == QLatin1String("SUM")) {
        if (more < 4)
            insertBox(insertSum(more, 0xAA));
        else if (more < 8)
            insertBox(insertSum(more - 4, 0xA9));
        else if (more < 12)
            insertBox(insertSum(more - 8, 0x7E));
        else if (more < 16)
            insertBox(insertSum(more - 12, 0x80));
    }
    if (id == QLatin1String("INT")) {
        if (more < 4)
            insertBox(insertSum(more, 0x97));
        else if (more < 8)
            insertBox(insertSum(more - 4, 0xB0));
        else if (more < 12)
            insertBox(insertSum(more - 8, 0xB1));
    }
    if (id == QLatin1String("Brace")) {
        insertBox(new MBrace(new MRow(new MI(QString())), more));
    }
    if (id == QLatin1String("MTable")) {
        int r = 5, c = 5;
        switch (more) {
        case 0: r = 1; c = 2; break;
        case 1: r = 2; c = 1; break;
        case 2: r = 2; c = 2; break;
        case 3: r = 1; c = 3; break;
        case 4: r = 3; c = 1; break;
        case 5: r = 3; c = 3; break;
        case 6: r = 1; c = 4; break;
        case 7: r = 4; c = 1; break;
        case 8: r = 4; c = 4; break;
        default: r = 5; c = 5; break;
        }
        insertBox(new MTable(r, c));
    }
    redraw();
}

void MathEditWidget::insertFuncOperator(const QString& id, int more)
{
    if (!m_bCanAdd)
        return;
    Box* box = nullptr;
    if (more == 0) {
        box = new MO(id);
        insertBox(box);
    }
    if (more == 1) {
        box = new MSubSup(new MRow(new MO(id)), nullptr, new MRow(new MI(QString())));
        insertBox(box);
    }
    if (more == 2) {
        box = new MSubSup(new MRow(new MO(id)), new MRow(new MI(QString())), nullptr);
        insertBox(box);
    }
    if (more == 3) {
        box = new MUnderOver(new MRow(new MO(id)), nullptr, new MRow(new MI(QString())));
        insertBox(box);
    }
    redraw();
}

bool MathEditWidget::parseFormula()
{
    Box* box = nullptr;
    ParserMathText parser(m_formula, &m_entities);
    try {
        box = parser.parse();
        m_startBox = nullptr;
        m_endBox = nullptr;
        delete m_math;
        m_math = box;
        m_cursor->setRoot(m_math);
        m_cursor->setBox(m_math->boxAt(0));
        m_math->setFontSize(m_baseFontSize);
        redraw();
    } catch (const ParseError&) {
        delete box;
        return false;
    }
    return true;
}

QString MathEditWidget::getMathML()
{
    if (!m_math)
        return QString();
    return m_math->toMathML(1);
}

QString MathEditWidget::holderToMathML(const QVector<Box*>& boxes)
{
    const bool omit = (boxes.size() == 1 && boxes[0]->className() != QLatin1String("MSymbol"));
    QString st;
    if (!omit)
        st = QStringLiteral("<mrow>\r\n");
    for (Box* b : boxes) {
        if (!omit)
            st += b->toMathML(1) + QStringLiteral("\r\n");
        else
            st += b->toMathML(0);
    }
    if (!omit)
        st += QStringLiteral("</mrow>");
    return st;
}

QImage MathEditWidget::renderSelection(const QVector<Box*>& boxes)
{
    if (boxes.isEmpty())
        return QImage();
    ensureLayout();
    const int left = boxes[0]->left();
    int top = boxes[0]->top();
    int width = 0;
    int maxAscent = 0;
    int maxDescent = 0;
    for (Box* b : boxes) {
        top = qMin(top, b->top());
        width += b->width();
        maxAscent = qMax(maxAscent, b->ascent());
        maxDescent = qMax(maxDescent, b->descent());
    }
    const int height = maxAscent + maxDescent;
    if (width <= 0 || height <= 0)
        return QImage();
    int scale = 2;
    while (scale > 1 && (width * scale > 8000 || height * scale > 8000))
        --scale;
    QImage img(width * scale, height * scale, QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.scale(scale, scale);
    p.translate(-left, -top);
    for (Box* b : boxes)
        b->setSelect(!b->isSelected());
    for (Box* b : boxes)
        b->draw(&p);
    for (Box* b : boxes)
        b->setSelect(!b->isSelected());
    p.end();
    return img;
}

void MathEditWidget::copyToClipboard()
{
    if (!m_startBox || !m_endBox)
        return;
    Box* parent = m_startBox->parent();
    if (!parent)
        return;
    const int k = m_startBox->index();
    const int l = m_endBox->index();
    QVector<Box*> sel;
    for (int i = k; i <= l; ++i) {
        Box* b = parent->boxAt(i);
        if (b)
            sel.append(b);
    }
    if (sel.isEmpty())
        return;
    const QByteArray data = serializeBoxHolder(sel);
    auto* mime = new QMimeData();
    mime->setData(QString::fromLatin1(kMimeMathEdit), data);
    mime->setData(QString::fromLatin1(kMimeWinMathEq), data);
    if (m_copyMathML)
        mime->setText(holderToMathML(sel));
    if (m_copyImage) {
        const QImage img = renderSelection(sel);
        if (!img.isNull())
            mime->setImageData(img);
    }
    QGuiApplication::clipboard()->setMimeData(mime);
}

void MathEditWidget::pasteFromClipboard()
{
    if (!m_math || !m_cursor)
        return;
    const QMimeData* mime = QGuiApplication::clipboard()->mimeData();
    if (!mime)
        return;
    QByteArray data;
    if (mime->hasFormat(QString::fromLatin1(kMimeMathEdit)))
        data = mime->data(QString::fromLatin1(kMimeMathEdit));
    else if (mime->hasFormat(QString::fromLatin1(kMimeWinMathEq)))
        data = mime->data(QString::fromLatin1(kMimeWinMathEq));
    if (data.isEmpty())
        return;
    QVector<Box*> temp;
    if (!deserializeBoxHolder(data, temp))
        return;
    if (temp.isEmpty())
        return;
    deleteSelection();
    Box* box = nullptr;
    Box* box1 = m_cursor->parent();
    if (!box1) {
        for (Box* b : temp) delete b;
        return;
    }
    int k = m_cursor->index();
    bool flag = m_cursor->isEndBox();
    if (m_cursor->isTemplate() && m_cursor->childrenCount() == 0) {
        box1->deleteBox(k);
        --k;
    }
    for (int i = 0; i < temp.size(); ++i) {
        box = temp[i];
        if (flag || k < 0) {
            box1->insertBox(k + 1, box);
            ++k;
        } else if (k >= 0) {
            box1->insertBox(k, box);
            flag = true;
        }
    }
    if (box) {
        m_cursor->setBox(box);
        m_cursor->setEndBox(true);
    }
    redraw();
}

void MathEditWidget::cutToClipboard()
{
    if (!m_startBox || !m_endBox)
        return;
    copyToClipboard();
    deleteSelection();
    redraw();
}

bool MathEditWidget::saveFile(const QString& fileName)
{
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, QString(), file.errorString());
        return false;
    }
    const QByteArray data = serializeBoxTree(m_math);
    if (file.write(data) != data.size()) {
        QMessageBox::warning(this, QString(), file.errorString());
        return false;
    }
    file.close();
    return true;
}

bool MathEditWidget::openFile(const QString& fileName)
{
    if (!m_math || !m_cursor)
        return false;
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, QString(), file.errorString());
        return false;
    }
    const QByteArray data = file.readAll();
    file.close();
    Box* box = deserializeBoxTree(data);
    if (!box) {
        QMessageBox::warning(this, QString(), QStringLiteral("Invalid math equation file"));
        return false;
    }
    if (box->className() != QLatin1String("MRow") || box->childrenCount() == 0) {
        delete box;
        QMessageBox::warning(this, QString(), QStringLiteral("Invalid math equation file"));
        return false;
    }
    m_cursor->destroyCaret();
    delete m_math;
    m_math = box;
    m_cursor->setRoot(m_math);
    m_cursor->setBox(m_math->boxAt(0));
    m_startBox = nullptr;
    m_endBox = nullptr;
    m_math->setFontSize(m_baseFontSize);
    redraw();
    return true;
}

bool MathEditWidget::exportToWmf(const QString& fileName)
{
    if (!m_math)
        return false;
    ensureLayout();
    const QRect r = m_math->rect();
    if (r.width() <= 0 || r.height() <= 0)
        return false;
#ifdef Q_OS_WIN
    const int scale = 4;
    const int pad = 4;
    const int outW = r.width() + pad * 2;
    const int outH = r.height() + pad * 2;
    QImage img(outW * scale, outH * scale, QImage::Format_RGB32);
    img.fill(Qt::white);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        p.scale(scale, scale);
        p.translate(-(r.left() - pad), -(r.top() - pad));
        m_math->draw(&p);
    }
    HDC refDC = CreateCompatibleDC(nullptr);
    if (!refDC)
        return false;
    RECT rc;
    rc.left = 0;
    rc.top = 0;
    rc.right = MulDiv(outW * 100, GetDeviceCaps(refDC, HORZSIZE), GetDeviceCaps(refDC, HORZRES));
    rc.bottom = MulDiv(outH * 100, GetDeviceCaps(refDC, VERTSIZE), GetDeviceCaps(refDC, VERTRES));
    HDC emfDC = CreateEnhMetaFileW(refDC, nullptr, &rc, L"Formula\0Image\0\0");
    if (!emfDC) {
        DeleteDC(refDC);
        return false;
    }
    SetMapMode(emfDC, MM_TEXT);
    QImage rgb = img.convertToFormat(QImage::Format_RGB32);
    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = rgb.width();
    bmi.bmiHeader.biHeight = -rgb.height();
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    SetStretchBltMode(emfDC, HALFTONE);
    SetBrushOrgEx(emfDC, 0, 0, nullptr);
    StretchDIBits(emfDC, 0, 0, outW, outH, 0, 0, rgb.width(), rgb.height(),
                  rgb.constBits(), &bmi, DIB_RGB_COLORS, SRCCOPY);
    HENHMETAFILE hEmf = CloseEnhMetaFile(emfDC);
    DeleteDC(refDC);
    if (!hEmf)
        return false;
    const QString nativePath = QDir::toNativeSeparators(fileName);
    HENHMETAFILE hCopy = CopyEnhMetaFileW(hEmf, reinterpret_cast<LPCWSTR>(nativePath.utf16()));
    DeleteEnhMetaFile(hEmf);
    if (hCopy) {
        DeleteEnhMetaFile(hCopy);
        return true;
    }
    return false;
#else
    Q_UNUSED(fileName);
    return false;
#endif
}
