#pragma once

#include <QByteArray>
#include <QDataStream>
#include <QFont>
#include <QPainter>
#include <QRect>
#include <QString>
#include <QVector>

class Box
{
public:
    Box();
    virtual ~Box();

    void setWidth(int n) { m_width = n; }
    int width() const { return m_width; }
    void setHeight(int n) { m_height = n; }
    int height() const { return m_height; }
    void setAscent(int n) { m_ascent = n; }
    int ascent() const { return m_ascent; }
    int descent() const { return m_height - m_ascent; }
    void setLeft(int n) { m_left = n; }
    int left() const { return m_left; }
    void setTop(int n) { m_top = n; }
    int top() const { return m_top; }
    virtual void setCoord(int cx, int cy);
    QRect rect() const { return QRect(m_left, m_top, m_width, m_height); }

    void setSelected(bool b) { m_selected = b; }
    bool isSelected() const { return m_selected; }
    virtual void setSelect(bool b);
    virtual bool isTemplate() const;
    virtual void setTemplate(bool b) { m_template = b; }

    void setIndex(int n) { m_index = n; }
    int index() const { return m_index; }
    void setParent(Box* p) { m_parent = p; }
    Box* parent() const { return m_parent; }

    virtual void setFontSize(int n) { m_fontSize = n; }
    int fontSize() const { return m_fontSize; }

    virtual void addBox(Box* box);
    virtual int childrenCount() const;
    virtual Box* boxAt(int index) const;
    virtual void setBox(int index, Box* box);
    virtual void insertBox(int index, Box* box);
    virtual void deleteBox(int index);
    virtual Box* removeBox(int index);

    virtual void layout(QPainter* painter = nullptr);
    virtual void draw(QPainter* painter);
    virtual QString className() const;
    virtual QString signature() const { return className(); }
    virtual QString toMathML(int level);
    virtual QString toLaTeX();

    virtual void write(QDataStream& out) const;
    virtual bool read(QDataStream& in);

    static Box* create(const QString& type);

protected:
    bool m_selected = false;
    bool m_template = false;
    int m_index = 0;
    int m_width = 0;
    int m_height = 0;
    int m_left = 0;
    int m_top = 0;
    int m_ascent = 0;
    int m_fontSize = 12;
    Box* m_parent = nullptr;
};

class CompositeBox : public Box
{
public:
    CompositeBox();
    ~CompositeBox() override;

    void addBox(Box* box) override;
    void deleteBox(int index) override;
    Box* boxAt(int index) const override;
    int childrenCount() const override;
    void insertBox(int index, Box* box) override;
    void setBox(int index, Box* box) override;
    Box* removeBox(int index) override;
    void setSelect(bool b) override;
    bool isTemplate() const override;
    void setFontSize(int n) override;
    void draw(QPainter* painter) override;
    void layout(QPainter* painter) override;

    void write(QDataStream& out) const override;
    bool read(QDataStream& in) override;

protected:
    QVector<Box*> m_children;
};

class TextBox : public Box
{
public:
    TextBox();
    QString data() const { return m_data; }
    void setData(const QString& st);
    void layout(QPainter* painter) override;
    void draw(QPainter* painter) override;
    void write(QDataStream& out) const override;
    bool read(QDataStream& in) override;

protected:
    QFont effectiveFont() const;
    QString displayData() const;
    QString m_data;
    bool m_bInverted = false;
    QString m_fontName = QStringLiteral("Times New Roman");
    quint8 m_charSet = 0;
    quint8 m_italic = 0;
    QString m_strMathML;
    QString m_strLaTeX;
    QString m_strForm = QStringLiteral("infix");
};

class MI : public TextBox
{
public:
    explicit MI(const QString& st = QString());
    QString className() const override { return QStringLiteral("MI"); }
    QString toMathML(int level) override;
};

class MN : public TextBox
{
public:
    explicit MN(const QString& st = QString());
    QString className() const override { return QStringLiteral("MN"); }
    QString toMathML(int level) override;
};

class MO : public TextBox
{
public:
    MO();
    explicit MO(const QString& st, const QString& mathml = QString(),
                 const QString& latex = QString(), const QString& form = QStringLiteral("infix"));
    void layout(QPainter* painter) override;
    void draw(QPainter* painter) override;
    QString className() const override { return QStringLiteral("MO"); }
    QString toMathML(int level) override;
};

class Entity : public TextBox
{
public:
    Entity();
    Entity(quint8 code, const QString& fontName, const QString& entity,
           const QString& mathml, const QString& latex, bool isOperator, bool inverted);
    void layout(QPainter* painter) override;
    void draw(QPainter* painter) override;
    void setFontSize(int n) override;
    QString className() const override;
    QString signature() const override { return QStringLiteral("MEntity"); }
    QString toMathML(int level) override;
    void write(QDataStream& out) const override;
    bool read(QDataStream& in) override;

private:
    quint8 m_charCode = 0;
    QString m_strEntity;
    bool m_bOperator = false;
};

class MRow : public CompositeBox
{
public:
    MRow() = default;
    explicit MRow(Box* box1);
    MRow(Box* box1, Box* box2);
    MRow(Box* box1, Box* box2, Box* box3);
    void layout(QPainter* painter) override;
    void draw(QPainter* painter) override;
    void setCoord(int cx, int cy) override;
    QString className() const override { return QStringLiteral("MRow"); }
    QString toMathML(int level) override;
};

class MFrac : public CompositeBox
{
public:
    MFrac(Box* box1, Box* box2);
    MFrac() = default;
    void layout(QPainter* painter) override;
    void draw(QPainter* painter) override;
    void setCoord(int cx, int cy) override;
    QString className() const override { return QStringLiteral("MF"); }
    QString toMathML(int level) override;

private:
    int penWidth() const;
    int gap() const;
};

class MRoot : public CompositeBox
{
public:
    explicit MRoot(Box* box1, Box* box2 = nullptr);
    MRoot() = default;
    void setFontSize(int n) override;
    void layout(QPainter* painter) override;
    void setCoord(int cx, int cy) override;
    void draw(QPainter* painter) override;
    QString className() const override { return QStringLiteral("MRoot"); }
    QString toMathML(int level) override;
    void write(QDataStream& out) const override;
    bool read(QDataStream& in) override;

private:
    int penWidth() const;
    int gap() const;
    int m_nType = 2;
    int m_rw = 0;
    int m_rh = 0;
};

class MSubSup : public CompositeBox
{
public:
    MSubSup(Box* box1, Box* box2, Box* box3);
    MSubSup() = default;
    void layout(QPainter* painter) override;
    void setCoord(int cx, int cy) override;
    void setFontSize(int n) override;
    QString className() const override { return QStringLiteral("MSubSup"); }
    QString toMathML(int level) override;
    void write(QDataStream& out) const override;
    bool read(QDataStream& in) override;

private:
    int m_nType = 1;
    int m_e1 = 0;
    int m_e2 = 0;
};

class MUnderOver : public CompositeBox
{
public:
    MUnderOver(Box* box1, Box* box2, Box* box3);
    MUnderOver() = default;
    void layout(QPainter* painter) override;
    void setCoord(int cx, int cy) override;
    void setFontSize(int n) override;
    QString className() const override { return QStringLiteral("MUnderOver"); }
    QString toMathML(int level) override;
    void write(QDataStream& out) const override;
    bool read(QDataStream& in) override;

private:
    int gap() const;
    int m_nType = 1;
};

class MSymbol : public CompositeBox
{
public:
    MSymbol(Box* box1, Box* box2 = nullptr, Box* box3 = nullptr, quint8 symbol = 0xAA);
    MSymbol() = default;
    void layout(QPainter* painter) override;
    void setCoord(int cx, int cy) override;
    void draw(QPainter* painter) override;
    void setFontSize(int n) override;
    QString className() const override { return QStringLiteral("MSymbol"); }
    QString toMathML(int level) override;
    void write(QDataStream& out) const override;
    bool read(QDataStream& in) override;

private:
    int m_nType = 1;
    quint8 m_symbolChar = 0xAA;
    int m_nWidthSymbol = 0;
    int m_nHeightSymbol = 0;
    int m_nExtra = 0;
    int m_nLeftSymbol = 0;
    int m_nTopSymbol = 0;
};

class MBrace : public CompositeBox
{
public:
    explicit MBrace(Box* box, int nType = 0);
    MBrace() = default;
    void layout(QPainter* painter) override;
    void draw(QPainter* painter) override;
    void setCoord(int cx, int cy) override;
    QString className() const override { return QStringLiteral("MBrace"); }
    QString toMathML(int level) override;
    void write(QDataStream& out) const override;
    bool read(QDataStream& in) override;

private:
    int penWidth() const;
    int m_nType = 0;
    int m_BraceWidth = 0;
    bool m_bUseReplace = false;
    quint8 m_BraceChar1 = 0, m_BraceChar2 = 0, m_BraceChar3 = 0;
    quint8 m_BraceChar4 = 0, m_BraceChar5 = 0, m_BraceChar6 = 0;
    quint8 m_BraceReplace1 = 0, m_BraceReplace2 = 0;
};

class MTable : public CompositeBox
{
public:
    MTable(int rows, int cols);
    MTable() = default;
    void layout(QPainter* painter) override;
    void draw(QPainter* painter) override;
    void setCoord(int cx, int cy) override;
    Box* cellAt(int row, int col);
    QString className() const override { return QStringLiteral("MTable"); }
    QString toMathML(int level) override;
    void write(QDataStream& out) const override;
    bool read(QDataStream& in) override;

private:
    int m_rows = 0;
    int m_cols = 0;
    int m_colSpace = 0;
    int m_rowSpace = -1;
    bool m_bEqualColWidth = false;
    QVector<int> m_colWidth;
    QVector<int> m_rowHeight;
    QVector<int> m_rowAscent;
};

class MOver : public CompositeBox
{
public:
    explicit MOver(Box* box, int nType = 1);
    MOver() = default;
    void layout(QPainter* painter) override;
    void draw(QPainter* painter) override;
    void setCoord(int cx, int cy) override;
    QString className() const override { return QStringLiteral("MOver"); }
    QString toMathML(int level) override;
    void write(QDataStream& out) const override;
    bool read(QDataStream& in) override;

private:
    int penWidth() const;
    int gap() const;
    int m_nType = 1;
};

// Serialization helpers for single trees and clipboard holders.
QByteArray serializeBoxTree(const Box* box);
Box* deserializeBoxTree(const QByteArray& data);
QByteArray serializeBoxHolder(const QVector<Box*>& boxes);
bool deserializeBoxHolder(const QByteArray& data, QVector<Box*>& boxes);
