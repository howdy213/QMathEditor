#pragma once

#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPointF>
#include <QPolygon>
#include <QString>
#include <QtMath>
#include <string>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace Render {

constexpr int kDefaultCharset = 0;
constexpr int kSymbolCharset = 2;

inline int pixelSize(int pointSize)
{
    return qMax(1, qRound(pointSize * 96.0 / 72.0));
}

inline QString symbolText(const QString& s)
{
    QString out;
    out.reserve(s.size());
    for (QChar c : s) {
        ushort u = c.unicode();
        if (u >= 0x20 && u <= 0xFF)
            out.append(QChar(0xF000 + u));
        else
            out.append(c);
    }
    return out;
}

inline QString resolvedFamily(const QString& family)
{
    QString fam = family;
    // The original used a proprietary Lucida Bright Math Italic face for
    // relation symbols.  Use the regular Times face with Unicode glyphs.
    if (fam.compare(QStringLiteral("Lucida Bright Math Italic"), Qt::CaseInsensitive) == 0)
        fam = QStringLiteral("Times New Roman");
    if (fam.compare(QStringLiteral("Lucida Math Bright Extension"), Qt::CaseInsensitive) == 0)
        fam = QStringLiteral("Times New Roman");
    return fam;
}

inline QFont makeFont(const QString& family, int pointSize, bool italic, bool symbol)
{
    QFont f;
    f.setFamily(resolvedFamily(family));
    f.setPixelSize(pixelSize(pointSize));
    f.setItalic(italic);
    if (symbol)
        f.setStyleStrategy(QFont::NoFontMerging);
    return f;
}

inline QFontMetrics metrics(const QFont& f)
{
    return QFontMetrics(f);
}

struct TextMetrics
{
    int ascent = 0;
    int descent = 0;
    int height = 0;
};

// Match the GDI TEXTMETRIC values used by the original MFC implementation so
// that vertical alignment and line heights are identical.
inline TextMetrics textMetrics(const QString& family, int pointSize, bool italic, bool symbol)
{
    if (!symbol) {
#ifdef Q_OS_WIN
        const QString fam = resolvedFamily(family);
        const QString key = QStringLiteral("%1|%2|%3").arg(fam).arg(pointSize).arg(italic ? 1 : 0);
        static QHash<QString, TextMetrics> cache;
        const auto it = cache.constFind(key);
        if (it != cache.constEnd())
            return it.value();

        TextMetrics m;
        HDC dc = CreateCompatibleDC(nullptr);
        if (dc) {
            const std::wstring wfam = fam.toStdWString();
            HFONT hf = CreateFontW(-pixelSize(pointSize), 0, 0, 0, FW_NORMAL,
                                   italic ? TRUE : FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                                   DEFAULT_PITCH | FF_DONTCARE, wfam.c_str());
            if (hf) {
                HGDIOBJ old = SelectObject(dc, hf);
                TEXTMETRICW tm;
                if (GetTextMetricsW(dc, &tm)) {
                    m.ascent = tm.tmAscent;
                    m.descent = tm.tmDescent;
                    m.height = tm.tmHeight;
                }
                SelectObject(dc, old);
                DeleteObject(hf);
            }
            DeleteDC(dc);
        }
        if (m.height > 0) {
            cache.insert(key, m);
            return m;
        }
#endif
    }
    const QFontMetrics fm(makeFont(family, pointSize, italic, symbol));
    TextMetrics m;
    m.ascent = fm.ascent();
    m.descent = fm.descent();
    m.height = fm.height();
    return m;
}

inline QString mappedText(const QString& data, int charset)
{
    return charset == kSymbolCharset ? symbolText(data) : data;
}

inline void drawGdiChord(QPainter* p, int left, int top, int right, int bottom,
                         int sx, int sy, int ex, int ey, const QColor& color)
{
    if (!p || right <= left || bottom <= top)
        return;
    const double cx = (left + right) / 2.0;
    const double cy = (top + bottom) / 2.0;
    const double rx = (right - left) / 2.0;
    const double ry = (bottom - top) / 2.0;
    auto angleOf = [&](int x, int y) {
        return qRadiansToDegrees(qAtan2(-(y - cy) / ry, (x - cx) / rx));
    };
    double a0 = angleOf(sx, sy);
    double a1 = angleOf(ex, ey);
    double span = a1 - a0;
    while (span < 0)
        span += 360.0;
    if (span > 360.0)
        span = 360.0;

    QPainterPath path;
    path.arcMoveTo(QRectF(left, top, right - left, bottom - top), a0);
    path.arcTo(QRectF(left, top, right - left, bottom - top), a0, span);
    path.closeSubpath();
    p->save();
    p->setPen(Qt::NoPen);
    p->setBrush(color);
    p->drawPath(path);
    p->restore();
}

inline void fillPolygon(QPainter* p, const QPolygon& poly, const QColor& color, bool outline = false)
{
    if (!p)
        return;
    p->save();
    if (outline)
        p->setPen(QPen(color, 1));
    else
        p->setPen(Qt::NoPen);
    p->setBrush(color);
    p->drawPolygon(poly);
    p->restore();
}

} // namespace Render
