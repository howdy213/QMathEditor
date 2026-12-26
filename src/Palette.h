#pragma once

#include <QAbstractButton>
#include <QImage>
#include <QPixmap>
#include <QString>
#include <QWidget>

class PalettePopup : public QWidget
{
    Q_OBJECT
public:
    PalettePopup(const QImage& strip, int imageWidth, int cols, int selection,
                 QWidget* parent = nullptr);
    int selection() const { return m_selection; }

signals:
    void chosen(int index);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    QPixmap iconAt(int index) const;
    int indexAt(const QPoint& pos) const;
    QRect cellRect(int index) const;
    void confirm(int index);

    QImage m_strip;
    int m_imageWidth = 21;
    int m_cols = 1;
    int m_rows = 1;
    int m_count = 0;
    int m_selection = 0;
    int m_hover = -1;
};

class PaletteButton : public QAbstractButton
{
    Q_OBJECT
public:
    PaletteButton(const QImage& strip, int imageWidth, int cols,
                  const QString& tooltip, QWidget* parent = nullptr);
    int selection() const { return m_selection; }
    void setSelection(int n);
    QSize sizeHint() const override { return QSize(47, 23); }

signals:
    void selected(int index);

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    QPixmap iconAt(int index) const;
    void openPalette();

    QImage m_strip;
    int m_imageWidth = 21;
    int m_cols = 1;
    int m_count = 0;
    int m_selection = 0;
    bool m_hover = false;
    bool m_down = false;
    PalettePopup* m_popup = nullptr;
};

QImage loadImageResource(const QString& name);
