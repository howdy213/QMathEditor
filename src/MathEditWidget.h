#pragma once

#include <QImage>
#include <QPoint>
#include <QRect>
#include <QString>
#include <QVector>
#include <QWidget>

#include "Box.h"
#include "Cursor.h"
#include "Entity.h"

class QScrollBar;
class QTimer;

class MathEditWidget : public QWidget
{
    Q_OBJECT
public:
    explicit MathEditWidget(QWidget* parent = nullptr);
    ~MathEditWidget() override;

    void setCopyOption(bool mathml, bool image);
    bool openFile(const QString& fileName);
    bool saveFile(const QString& fileName);
    bool exportToWmf(const QString& fileName);
    QString getMathML();

    void insertSpecialElement(const QString& name);
    Box* insertEntity(const QString& name);
    void addMathEntity(const QString& entity, const QString& fontname,
                       const QString& mathmlname, const QString& latexname,
                       bool inverted, bool isOperator, quint8 code);
    MathEntity getEntityInfo(const QString& entity) const;

    bool parseFormula();
    QString getFormulaText() const { return m_formula; }
    void setFormulaText(const QString& formula) { m_formula = formula; }

    void insertFuncOperator(const QString& id, int more);
    void clearSelection();
    void setEndSel(Box* box) { m_endBox = box; }
    void setStartSel(Box* box) { m_startBox = box; }
    void setCursor(Box* box, bool bEndBox = true);
    Box* getEndSelect() const { return m_endBox; }
    Box* getStartSelect() const { return m_startBox; }
    int getBaseFontSize() const { return m_baseFontSize; }
    void setBaseFontSize(int n);

    void insertElement(const QString& id, int more = 0);
    void destroyMath();
    Box* getMath() const { return m_math; }
    void setMath(Box* box) { m_math = box; }

    void enableScrollBars();
    int getTopMargin() const { return m_topMargin; }
    void setTopMargin(int n) { m_topMargin = n; }
    int getLeftMargin() const { return m_leftMargin; }
    void setLeftMargin(int n) { m_leftMargin = n; }

    const EntityTable& entityTable() const { return m_entities; }
    int scrollX() const;
    int scrollY() const;
    void showCaret();
    void hideCaret();
    void destroyCaret();

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    friend class Cursor;

    struct Origin
    {
        bool isOperator = false;
        QString name;
        QString mathml;
        QString latex;
    };

    void initOrigins();
    void loadEntities();
    void onChar(uint nChar);
    void redraw(bool resetScroll = true);
    void resetScrollBar();
    void checkCaretVisible();
    int findOriginalChar(const QString& st) const;
    void processShortCut(uint nChar);
    void processRIGHTkey(bool sh);
    void processLEFTkey(bool sh);
    void processHOMEkey(bool sh);
    void processENDkey(bool sh);
    void drawMath(QPainter* painter);
    void processBackSpaceKey();
    void processDelKey();
    Box* insertRoot(int more);
    Box* insertUnderOver(int nType);
    Box* insertSum(int more = 0, quint8 ch = 0xAA);
    void selectBox(Box* box, bool b);
    void insertBox(Box* box);
    int deleteSelection();
    void cutToClipboard();
    void pasteFromClipboard();
    void copyToClipboard();
    QImage renderSelection(const QVector<Box*>& boxes);
    QString holderToMathML(const QVector<Box*>& boxes);
    QRect contentRect() const;
    void ensureLayout();

    Box* m_endBox = nullptr;
    Box* m_startBox = nullptr;
    Cursor* m_cursor = nullptr;
    Box* m_math = nullptr;
    EntityTable m_entities;
    QVector<Origin> m_origins;

    bool m_copyMathML = true;
    bool m_copyImage = true;
    bool m_bCanAdd = true;
    int m_topMargin = 1;
    int m_leftMargin = 1;
    int m_baseFontSize = 12;
    QString m_formula;

    QScrollBar* m_hbar = nullptr;
    QScrollBar* m_vbar = nullptr;
    bool m_scrollEnabled = false;

    QTimer* m_caretTimer = nullptr;
    bool m_caretShown = false;
    bool m_caretOn = false;
};
