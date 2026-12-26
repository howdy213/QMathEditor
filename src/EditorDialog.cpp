#include "EditorDialog.h"
#include "AboutDialog.h"
#include "MathEditWidget.h"
#include "Palette.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QGroupBox>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QShowEvent>
#include <QTextStream>

namespace {
int dx(int dlu) { return qRound(dlu * 1.5); }
int dy(int dlu) { return qRound(dlu * 1.625); }
} // namespace

EditorDialog::EditorDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Mathematical Formula Editor"));
    setFixedSize(dx(354), dy(309));
    setFont(QFont(QStringLiteral("MS Shell Dlg 2"), 8));
    QIcon icon;
    icon.addFile(QStringLiteral(":/images/QMathEditor.ico"));
    if (icon.isNull())
        icon = QIcon(QPixmap::fromImage(loadImageResource(QStringLiteral("QMathEditor.ico"))));
    setWindowIcon(icon);

    initToolbarEntity();

    auto makeButton = [this](const QString& text, int x, int y, int w, int h) {
        auto* b = new QPushButton(text, this);
        b->setGeometry(dx(x), dy(y), dx(w), dy(h));
        b->setAutoDefault(false);
        b->setDefault(false);
        return b;
    };

    auto* undo = makeButton(QStringLiteral("Undo"), 5, 4, 33, 14);
    auto* redo = makeButton(QStringLiteral("Redo"), 42, 4, 33, 14);
    Q_UNUSED(undo);
    Q_UNUSED(redo);

    m_editor = new MathEditWidget(this);
    m_editor->setGeometry(dx(5), dy(40), dx(344), dy(186));

    // Row 1 palette buttons.
    makePalette(QStringLiteral("Operator.bmp"), 21, 3, QStringLiteral("Special Operators"), 86, 4, BtnEquation);
    makePalette(QStringLiteral("frs.bmp"), 21, 3, QStringLiteral("Common equations"), 120, 4, BtnPbyq);
    makePalette(QStringLiteral("function.bmp"), 32, 4, QStringLiteral("Functions"), 154, 4, BtnFunction);
    makePalette(QStringLiteral("arrows.bmp"), 21, 3, QStringLiteral("Arrows"), 188, 4, BtnArrows);
    makePalette(QStringLiteral("specialc.bmp"), 21, 4, QStringLiteral("Special Chars"), 222, 4, BtnCoreData);
    makePalette(QStringLiteral("Integrals.bmp"), 21, 4, QStringLiteral("Integrals"), 256, 4, BtnIntegral);
    makePalette(QStringLiteral("matrix.bmp"), 21, 3, QStringLiteral("Matrices"), 290, 4, BtnMatrix);

    // Row 2 palette buttons.
    makePalette(QStringLiteral("vector.bmp"), 21, 3, QStringLiteral("Vector, Over, Angle, Arc"), 86, 21, BtnVector);
    makePalette(QStringLiteral("braces.bmp"), 21, 4, QStringLiteral("Braces"), 120, 21, BtnBrace);
    makePalette(QStringLiteral("moresymb.bmp"), 21, 2, QStringLiteral("More symbols"), 154, 21, BtnDerivative);
    makePalette(QStringLiteral("upper_greek.bmp"), 21, 4, QStringLiteral("Upper Greek"), 188, 21, BtnUpperGreek);
    makePalette(QStringLiteral("lower_greek.bmp"), 21, 4, QStringLiteral("Lower Greek"), 222, 21, BtnLowerGreek);
    makePalette(QStringLiteral("sum.bmp"), 21, 4, QStringLiteral("Sums, Producs, Unions, Intersections"), 256, 21, BtnSum);
    makePalette(QStringLiteral("dotsymb.bmp"), 21, 3, QStringLiteral("Dot symbols"), 290, 21, BtnProd);

    auto* baseLabel = new QLabel(QStringLiteral("Base size"), this);
    baseLabel->setGeometry(dx(5), dy(23), dx(32), dy(9));

    m_fontSizeList = new QComboBox(this);
    m_fontSizeList->setGeometry(dx(42), dy(21), dx(33) + 8, dy(14));
    m_fontSizeList->setMaxVisibleItems(10);
    for (int i = 8; i <= 72; ++i)
        m_fontSizeList->addItem(QString::number(i));
    m_fontSizeList->setCurrentIndex(4);
    connect(m_fontSizeList, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) {
        if (idx >= 0)
            m_editor->setBaseFontSize(idx + 8);
    });

    m_formulaText = new QLineEdit(this);
    m_formulaText->setGeometry(dx(5), dy(230), dx(304), dy(14));
    m_formulaText->setText(QStringLiteral("x_12=(-b+-sqrt(b^2-4ac))/2a"));
    connect(m_formulaText, &QLineEdit::returnPressed, this, &EditorDialog::onParser);

    auto* parse = makeButton(QStringLiteral("Parse"), 315, 230, 34, 14);
    connect(parse, &QPushButton::clicked, this, &EditorDialog::onParser);

    auto* shortcuts1 = new QLabel(QStringLiteral("Ctrl+F: Fraction\nCtrl+L: Subscript\nCtrl+U: Supscript\nCtrl+R: Radical"), this);
    shortcuts1->setGeometry(dx(123), dy(253), dx(55) + 14, dy(32));
    shortcuts1->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    auto* shortcuts2 = new QLabel(QStringLiteral("Ctrl+C: Copy\nCtrl+X: Cut\nCtrl+V: Paste"), this);
    shortcuts2->setGeometry(dx(188), dy(253), dx(44) + 8, dy(26));
    shortcuts2->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    auto* group = new QGroupBox(QStringLiteral("Copying Options"), this);
    group->setGeometry(dx(5), dy(249), dx(106), dy(39));

    m_copyMathML = new QCheckBox(QStringLiteral("Translate to MathML"), group);
    m_copyMathML->setGeometry(dx(11 - 5), dy(260 - 249), dx(84) + 30, qMax(16, dy(8)));
    m_copyMathML->setChecked(true);

    m_copyImage = new QCheckBox(QStringLiteral("Windows metafile image"), group);
    m_copyImage->setGeometry(dx(11 - 5), dy(273 - 249), dx(95) + 10, qMax(16, dy(10)));
    m_copyImage->setChecked(true);

    connect(m_copyMathML, &QCheckBox::toggled, this, &EditorDialog::onResetCopyOptions);
    connect(m_copyImage, &QCheckBox::toggled, this, &EditorDialog::onResetCopyOptions);

    auto* logo = new QLabel(this);
    logo->setGeometry(dx(239), dy(249), dx(109), dy(36));
    logo->setPixmap(QPixmap::fromImage(loadImageResource(QStringLiteral("logo.bmp"))));
    logo->setAlignment(Qt::AlignCenter);
    logo->setStyleSheet(QStringLiteral("QLabel { border: 1px solid #808080; background: white; }"));

    auto* openBtn = makeButton(QStringLiteral("Open..."), 47, 291, 44, 15);
    auto* saveBtn = makeButton(QStringLiteral("Save..."), 119, 291, 44, 15);
    auto* closeBtn = makeButton(QStringLiteral("Close"), 191, 291, 44, 15);
    auto* creditBtn = makeButton(QStringLiteral("Credit"), 263, 291, 44, 15);
    connect(openBtn, &QPushButton::clicked, this, &EditorDialog::onOpenFile);
    connect(saveBtn, &QPushButton::clicked, this, &EditorDialog::onSaveFile);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::close);
    connect(creditBtn, &QPushButton::clicked, this, &EditorDialog::onCredit);

    m_editor->setCopyOption(true, true);
    m_editor->enableScrollBars();
    m_editor->setFocus();
}

EditorDialog::~EditorDialog()
{
    if (m_editor)
        m_editor->destroyMath();
}

void EditorDialog::showEvent(QShowEvent* event)
{
    QDialog::showEvent(event);
    if (m_firstShow) {
        m_firstShow = false;
        m_editor->setFocus();
    }
}

PaletteButton* EditorDialog::makePalette(const QString& image, int imageWidth, int cols,
                                         const QString& tooltip, int x, int y, ButtonId id)
{
    const QImage strip = loadImageResource(image);
    auto* btn = new PaletteButton(strip, imageWidth, cols, tooltip, this);
    btn->setGeometry(dx(x), dy(y), dx(31), dy(14));
    connect(btn, &PaletteButton::selected, this, [this, id](int index) {
        onPaletteSelected(id, index);
    });
    return btn;
}

void EditorDialog::initToolbarEntity()
{
    m_lowerGreek = QStringList{
        "alpha", "beta", "chi", "delta", "epsi", "phi", "phiv", "gamma", "eta",
        "iota", "kappa", "lambda", "mu", "nu", "omicron", "pi", "theta", "rho",
        "sigma", "tau", "upsi", "piv", "omega", "xi", "psi", "zeta", "part", ""
    };
    m_upperGreek = QStringList{
        "Alpha", "Beta", "Chi", "Delta", "Epsi", "Phi", "Gamma", "Eta", "Iota",
        "thetav", "Kappa", "Lamda", "Mu", "Nu", "Omicron", "Pi", "Theta", "Rho",
        "Sigma", "Tau", "Upsilon", "sigmav", "Omega", "Xi", "Psi", "Zeta"
    };
    m_stdOp = QStringList{
        "plusmn", "mnplus", "divide", "le", "ge", "ne", "equiv", "ap", "cong",
        "cap", "cup", "sup", "supE", "nsub", "sub", "subE", "isin", "notin",
        "exist", "forall"
    };
    m_geoOp = QStringList{
        "infin", "esim", "sime", "wreath", "ang", "angmsd", "angsph", "par",
        "vangrt", "lrtri", "xutri", "bottom"
    };
    m_arrOp = QStringList{
        "rarr", "larr", "harr", "uarr", "darr", "varr",
        "rArr", "lArr", "hArr", "uArr", "dArr", "vArr"
    };
    m_dotOp = QStringList{
        "there4", "becaus", "ratio", "Colon", "minusd", "mDot",
        "mDDot", "homtht", "esdot", "eDot", "efDot", "erDot"
    };
    m_moreSym = QStringList{
        "not", "emptyv", "oplus", "ominus", "odot", "real", "image", "aleph"
    };
}

void EditorDialog::onPaletteSelected(ButtonId id, int index)
{
    if (index < 0) {
        m_editor->setFocus();
        return;
    }
    switch (id) {
    case BtnEquation:
        if (index < m_stdOp.size() && !m_stdOp[index].isEmpty())
            m_editor->insertSpecialElement(m_stdOp[index]);
        break;
    case BtnBrace:
        m_editor->insertElement(QStringLiteral("Brace"), index);
        break;
    case BtnCoreData:
        if (index < m_geoOp.size() && !m_geoOp[index].isEmpty())
            m_editor->insertSpecialElement(m_geoOp[index]);
        break;
    case BtnSum:
        m_editor->insertElement(QStringLiteral("SUM"), index);
        break;
    case BtnProd:
        if (index < m_dotOp.size() && !m_dotOp[index].isEmpty())
            m_editor->insertSpecialElement(m_dotOp[index]);
        break;
    case BtnFunction: {
        QString fid;
        int more = 0;
        switch (index) {
        case 0: fid = "sin"; more = 0; break;
        case 1: fid = "cos"; more = 0; break;
        case 2: fid = "tan"; more = 0; break;
        case 3: fid = "cot"; more = 0; break;
        case 4: fid = "sin"; more = 1; break;
        case 5: fid = "cos"; more = 1; break;
        case 6: fid = "tan"; more = 1; break;
        case 7: fid = "cot"; more = 1; break;
        case 8: fid = "sinh"; more = 0; break;
        case 9: fid = "cosh"; more = 0; break;
        case 10: fid = "tanh"; more = 0; break;
        case 11: fid = "coth"; more = 0; break;
        case 12: fid = "sinh"; more = 1; break;
        case 13: fid = "cosh"; more = 1; break;
        case 14: fid = "tanh"; more = 1; break;
        case 15: fid = "coth"; more = 1; break;
        case 16: fid = "exp"; more = 0; break;
        case 17: fid = "ln"; more = 0; break;
        case 18: fid = "ln"; more = 2; break;
        case 19: fid = "log"; more = 2; break;
        case 21: fid = "lim"; more = 3; break;
        default: break;
        }
        m_editor->insertFuncOperator(fid, more);
        break;
    }
    case BtnIntegral:
        m_editor->insertElement(QStringLiteral("INT"), index);
        break;
    case BtnDerivative:
        if (index < m_moreSym.size() && !m_moreSym[index].isEmpty())
            m_editor->insertSpecialElement(m_moreSym[index]);
        break;
    case BtnPbyq:
        if (index == 0)
            m_editor->insertElement(QStringLiteral("MFrac"));
        if (index == 1 || index == 2)
            m_editor->insertElement(QStringLiteral("MRoot"), index);
        if (index == 3)
            m_editor->insertElement(QStringLiteral("MSup"));
        if (index == 4)
            m_editor->insertElement(QStringLiteral("MSub"));
        if (index == 5)
            m_editor->insertElement(QStringLiteral("MSubSup"));
        if (index > 5)
            m_editor->insertElement(QStringLiteral("MUnderOver"), index);
        break;
    case BtnMatrix:
        m_editor->insertElement(QStringLiteral("MTable"), index);
        break;
    case BtnVector:
        m_editor->insertElement(QStringLiteral("MOver"), index);
        break;
    case BtnArrows:
        if (index < m_arrOp.size() && !m_arrOp[index].isEmpty())
            m_editor->insertSpecialElement(m_arrOp[index]);
        break;
    case BtnUpperGreek:
        if (index < m_upperGreek.size() && !m_upperGreek[index].isEmpty())
            m_editor->insertSpecialElement(m_upperGreek[index]);
        break;
    case BtnLowerGreek:
        if (index < m_lowerGreek.size() && !m_lowerGreek[index].isEmpty())
            m_editor->insertSpecialElement(m_lowerGreek[index]);
        break;
    default:
        break;
    }
    m_editor->setFocus();
}

void EditorDialog::onParser()
{
    QString st = m_formulaText->text();
    st = st.trimmed();
    if (st.isEmpty())
        return;
    m_editor->setFormulaText(st);
    m_editor->parseFormula();
    m_editor->setFocus();
}

void EditorDialog::onSaveFile()
{
    QString selectedFilter;
    QString fileName = QFileDialog::getSaveFileName(
        this, QStringLiteral("Save"), QString(),
        QStringLiteral("Math equation files (*.meq);;MathML files (*.mml);;Windows metafile (*.wmf)"),
        &selectedFilter);
    if (fileName.isEmpty())
        return;
    QString ext = QFileInfo(fileName).suffix().toLower();
    if (ext.isEmpty()) {
        if (selectedFilter.contains(QLatin1String("MathML")))
            ext = QStringLiteral("mml");
        else if (selectedFilter.contains(QLatin1String("metafile")))
            ext = QStringLiteral("wmf");
        else
            ext = QStringLiteral("meq");
        fileName += QLatin1Char('.') + ext;
    }
    if (ext == QLatin1String("wmf")) {
        if (!m_editor->exportToWmf(fileName))
            QMessageBox::warning(this, QString(), QStringLiteral("Could not export Windows metafile"));
    } else if (ext == QLatin1String("meq")) {
        m_editor->saveFile(fileName);
    } else {
        QFile file(fileName);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QMessageBox::warning(this, QString(), file.errorString());
        } else {
            QTextStream ts(&file);
            ts << m_editor->getMathML();
            file.close();
        }
    }
    m_editor->setFocus();
}

void EditorDialog::onOpenFile()
{
    const QString fileName = QFileDialog::getOpenFileName(
        this, QStringLiteral("Open"), QString(),
        QStringLiteral("Math equation files (*.meq)"));
    if (fileName.isEmpty())
        return;
    m_editor->openFile(fileName);
    m_editor->setFocus();
}

void EditorDialog::onResetCopyOptions()
{
    m_editor->setCopyOption(m_copyMathML->isChecked(), m_copyImage->isChecked());
}

void EditorDialog::onCredit()
{
    AboutDialog dlg(this);
    dlg.exec();
    m_editor->setFocus();
}
