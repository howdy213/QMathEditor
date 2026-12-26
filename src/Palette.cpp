#include "Palette.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QEnterEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPolygon>
#include <QScreen>

namespace {
QPixmap buildIcon(const QImage& strip, int imageWidth, int index)
{
    if (strip.isNull() || index < 0)
        return QPixmap();
    const int w = qMin(imageWidth, strip.width() - index * imageWidth);
    if (w <= 0)
        return QPixmap();
    QImage cell = strip.copy(index * imageWidth, 0, imageWidth, strip.height())
                      .convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < cell.height(); ++y) {
        QRgb* line = reinterpret_cast<QRgb*>(cell.scanLine(y));
        for (int x = 0; x < cell.width(); ++x) {
            if ((line[x] & 0x00FFFFFF) == 0x00FFFFFF)
                line[x] = qRgba(0, 0, 0, 0);
        }
    }
    return QPixmap::fromImage(cell);
}
} // namespace

QImage loadImageResource(const QString& name)
{
    QImage img(QStringLiteral(":/images/") + name);
    if (!img.isNull())
        return img;
    img.load(QCoreApplication::applicationDirPath() + QStringLiteral("/resources/images/") + name);
    if (!img.isNull())
        return img;
    return QImage(QCoreApplication::applicationDirPath() + QStringLiteral("/images/") + name);
}

// ===========================================================================
// PalettePopup
// ===========================================================================
PalettePopup::PalettePopup(const QImage& strip, int imageWidth, int cols, int selection,
                           QWidget* parent)
    : QWidget(parent, Qt::Popup)
    , m_strip(strip)
    , m_imageWidth(imageWidth)
    , m_cols(qMax(1, cols))
{
    setAttribute(Qt::WA_DeleteOnClose, true);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    m_count = strip.isNull() ? 0 : qMax(1, strip.width() / qMax(1, imageWidth));
    m_rows = qMax(1, (m_count + m_cols - 1) / m_cols);
    if (selection < 0 || selection >= m_count)
        selection = 0;
    m_selection = selection;
    const int stepW = m_imageWidth + 1;
    const int stepH = strip.height() + 1;
    setFixedSize(m_cols * stepW + 2, m_rows * stepH + 2);
}

QPixmap PalettePopup::iconAt(int index) const
{
    return buildIcon(m_strip, m_imageWidth, index);
}

QRect PalettePopup::cellRect(int index) const
{
    const int stepW = m_imageWidth + 1;
    const int stepH = m_strip.height() + 1;
    const int col = index % m_cols;
    const int row = index / m_cols;
    return QRect(1 + col * stepW, 1 + row * stepH, stepW, stepH);
}

int PalettePopup::indexAt(const QPoint& pos) const
{
    const int stepW = m_imageWidth + 1;
    const int stepH = m_strip.height() + 1;
    if (pos.x() < 1 || pos.y() < 1)
        return -1;
    const int col = (pos.x() - 1) / stepW;
    const int row = (pos.y() - 1) / stepH;
    if (col < 0 || col >= m_cols || row < 0 || row >= m_rows)
        return -1;
    const int idx = row * m_cols + col;
    if (idx >= m_count)
        return -1;
    return idx;
}

void PalettePopup::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), Qt::white);
    const int stepW = m_imageWidth + 1;
    const int stepH = m_strip.height() + 1;

    p.setPen(QColor(240, 240, 240));
    for (int i = 1; i < m_cols; ++i) {
        const int x = 1 + i * stepW;
        p.drawLine(x, 1, x, height() - 2);
    }
    for (int j = 1; j < m_rows; ++j) {
        const int y = 1 + j * stepH;
        p.drawLine(1, y, width() - 2, y);
    }

    const int hl = m_hover >= 0 ? m_hover : m_selection;
    if (hl >= 0 && hl < m_count) {
        const QRect cr = cellRect(hl);
        p.fillRect(cr.adjusted(0, 0, -1, -1), QColor(232, 232, 232));
        p.setPen(QColor(128, 128, 128));
        p.setBrush(Qt::NoBrush);
        p.drawRect(cr.adjusted(0, 0, -1, -1));
    }

    for (int i = 0; i < m_count; ++i) {
        const QRect cr = cellRect(i);
        const QPixmap pm = iconAt(i);
        if (!pm.isNull())
            p.drawPixmap(cr.left(), cr.top(), pm);
    }

    p.setPen(QColor(128, 128, 128));
    p.setBrush(Qt::NoBrush);
    p.drawRect(rect().adjusted(0, 0, -1, -1));
}

void PalettePopup::mouseMoveEvent(QMouseEvent* event)
{
    const int idx = indexAt(event->position().toPoint());
    if (idx != m_hover) {
        m_hover = idx;
        update();
    }
}

void PalettePopup::mousePressEvent(QMouseEvent* event)
{
    event->accept();
}

void PalettePopup::mouseReleaseEvent(QMouseEvent* event)
{
    const int idx = indexAt(event->position().toPoint());
    if (event->button() == Qt::LeftButton && idx >= 0)
        confirm(idx);
    else
        close();
}

void PalettePopup::keyPressEvent(QKeyEvent* event)
{
    const int key = event->key();
    if (key == Qt::Key_Escape) {
        close();
        event->accept();
        return;
    }
    if (key == Qt::Key_Return || key == Qt::Key_Enter) {
        confirm(m_selection);
        event->accept();
        return;
    }
    if (key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up || key == Qt::Key_Down) {
        int row = m_selection / m_cols;
        int col = m_selection % m_cols;
        if (key == Qt::Key_Left) {
            --col;
            if (col < 0) col = m_cols - 1;
        } else if (key == Qt::Key_Right) {
            ++col;
            if (col >= m_cols) col = 0;
        } else if (key == Qt::Key_Up) {
            --row;
            if (row < 0) row = m_rows - 1;
        } else {
            ++row;
            if (row >= m_rows) row = 0;
        }
        int idx = row * m_cols + col;
        if (idx >= m_count)
            idx = m_count - 1;
        if (idx >= 0) {
            m_selection = idx;
            m_hover = -1;
            update();
        }
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void PalettePopup::leaveEvent(QEvent* event)
{
    m_hover = -1;
    update();
    QWidget::leaveEvent(event);
}

void PalettePopup::confirm(int index)
{
    if (index < 0 || index >= m_count) {
        close();
        return;
    }
    m_selection = index;
    emit chosen(index);
    close();
}

// ===========================================================================
// PaletteButton
// ===========================================================================
PaletteButton::PaletteButton(const QImage& strip, int imageWidth, int cols,
                             const QString& tooltip, QWidget* parent)
    : QAbstractButton(parent)
    , m_strip(strip)
    , m_imageWidth(imageWidth)
    , m_cols(qMax(1, cols))
{
    setFocusPolicy(Qt::NoFocus);
    setToolTip(tooltip);
    setCursor(Qt::ArrowCursor);
    m_count = strip.isNull() ? 0 : qMax(1, strip.width() / qMax(1, imageWidth));
}

void PaletteButton::setSelection(int n)
{
    if (n < 0 || n >= m_count)
        return;
    m_selection = n;
    update();
}

QPixmap PaletteButton::iconAt(int index) const
{
    return buildIcon(m_strip, m_imageWidth, index);
}

void PaletteButton::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QRect r = rect();
    p.fillRect(r, palette().color(QPalette::Button));
    const bool active = m_down || m_popup;
    p.setPen(QColor(160, 160, 160));
    p.setBrush(Qt::NoBrush);
    p.drawRect(r.adjusted(0, 0, -1, -1));
    if (active) {
        p.setPen(QColor(96, 96, 96));
        p.drawLine(0, 0, r.width() - 1, 0);
        p.drawLine(0, 0, 0, r.height() - 1);
        p.setPen(QColor(255, 255, 255));
        p.drawLine(1, r.height() - 1, r.width() - 1, r.height() - 1);
        p.drawLine(r.width() - 1, 1, r.width() - 1, r.height() - 1);
    } else if (m_hover) {
        p.setPen(QColor(255, 255, 255));
        p.drawLine(1, 1, r.width() - 2, 1);
        p.drawLine(1, 1, 1, r.height() - 2);
        p.setPen(QColor(128, 128, 128));
        p.drawLine(1, r.height() - 2, r.width() - 2, r.height() - 2);
        p.drawLine(r.width() - 2, 1, r.width() - 2, r.height() - 2);
    }

    const int arrowW = 12;
    const int iconAreaRight = r.width() - arrowW - 1;
    const QPixmap pm = iconAt(m_selection);
    if (!pm.isNull()) {
        p.save();
        p.setClipRect(QRect(2, 0, qMax(0, iconAreaRight - 2), r.height()));
        p.drawPixmap(2, 0, pm);
        p.restore();
    }

    const int ax = r.width() - arrowW / 2 - 2;
    const int ay = r.height() / 2;
    QPolygon tri;
    tri << QPoint(ax - 3, ay - 1) << QPoint(ax + 3, ay - 1) << QPoint(ax, ay + 3);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(64, 64, 64));
    p.drawPolygon(tri);
}

void PaletteButton::enterEvent(QEnterEvent* event)
{
    m_hover = true;
    update();
    QAbstractButton::enterEvent(event);
}

void PaletteButton::leaveEvent(QEvent* event)
{
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(event);
}

void PaletteButton::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_down = true;
        update();
        event->accept();
        return;
    }
    QAbstractButton::mousePressEvent(event);
}

void PaletteButton::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        const bool wasDown = m_down;
        m_down = false;
        update();
        if (wasDown && rect().contains(event->position().toPoint()))
            openPalette();
        event->accept();
        return;
    }
    QAbstractButton::mouseReleaseEvent(event);
}

void PaletteButton::openPalette()
{
    if (m_popup)
        return;
    m_popup = new PalettePopup(m_strip, m_imageWidth, m_cols, m_selection, this);
    connect(m_popup, &PalettePopup::chosen, this, [this](int idx) {
        m_selection = idx;
        update();
        emit selected(idx);
    });
    connect(m_popup, &QObject::destroyed, this, [this]() {
        m_popup = nullptr;
        update();
    });
    QPoint pos = mapToGlobal(QPoint(0, height()));
    const QScreen* scr = screen();
    const QRect avail = scr ? scr->availableGeometry() : QRect(0, 0, 1920, 1080);
    if (pos.x() + m_popup->width() > avail.right())
        pos.setX(qMax(avail.left(), avail.right() - m_popup->width()));
    if (pos.y() + m_popup->height() > avail.bottom())
        pos.setY(qMax(avail.top(), mapToGlobal(QPoint(0, 0)).y() - m_popup->height()));
    m_popup->move(pos);
    m_popup->show();
    m_popup->setFocus();
    update();
}
