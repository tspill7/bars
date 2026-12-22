#include "canvas.h"

#include <QRgba64>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace bars {

Canvas::Canvas(QSize size, const SignalFormat &fmt)
    : m_image(size, fmt.bits <= 8 ? QImage::Format_RGB32 : QImage::Format_RGBX64)
    , m_fmt(fmt)
{
    fillAll(Level::grey(0.0));
}

void Canvas::fillAll(const Level &l) { fill(m_image.rect(), l); }

void Canvas::fill(const QRect &r, const Level &l)
{
    fillCodes(r, m_fmt.encode(l.r), m_fmt.encode(l.g), m_fmt.encode(l.b));
}

void Canvas::fillCodes(const QRect &rIn, int cr, int cg, int cb)
{
    const QRect r = rIn.intersected(m_image.rect());
    if (r.isEmpty())
        return;
    if (m_fmt.bits <= 8) {
        const quint32 px = qRgb(cr, cg, cb);
        for (int y = r.top(); y <= r.bottom(); ++y) {
            auto *line = reinterpret_cast<quint32 *>(m_image.scanLine(y));
            std::fill(line + r.left(), line + r.right() + 1, px);
        }
    } else {
        const int s = m_fmt.containerShift();
        const QRgba64 px = QRgba64::fromRgba64(quint16(cr << s), quint16(cg << s), quint16(cb << s), 0xffff);
        for (int y = r.top(); y <= r.bottom(); ++y) {
            auto *line = reinterpret_cast<QRgba64 *>(m_image.scanLine(y));
            std::fill(line + r.left(), line + r.right() + 1, px);
        }
    }
}

void Canvas::setRowLevels(int y0, int y1, const std::vector<Level> &row)
{
    setRowLevels(y0, y1, 0, row);
}

void Canvas::setRowLevels(int y0, int y1, int x0, const std::vector<Level> &segment)
{
    y0 = std::max(0, y0);
    y1 = std::min(height(), y1);
    if (y0 >= y1)
        return;
    const int n = std::min<int>(int(segment.size()), width() - x0);
    if (n <= 0 || x0 < 0)
        return;
    if (m_fmt.bits <= 8) {
        auto *first = reinterpret_cast<quint32 *>(m_image.scanLine(y0)) + x0;
        for (int i = 0; i < n; ++i) {
            const Level &l = segment[size_t(i)];
            first[i] = qRgb(m_fmt.encode(l.r), m_fmt.encode(l.g), m_fmt.encode(l.b));
        }
        for (int y = y0 + 1; y < y1; ++y)
            std::memcpy(reinterpret_cast<quint32 *>(m_image.scanLine(y)) + x0, first, size_t(n) * 4);
    } else {
        const int s = m_fmt.containerShift();
        auto *first = reinterpret_cast<QRgba64 *>(m_image.scanLine(y0)) + x0;
        for (int i = 0; i < n; ++i) {
            const Level &l = segment[size_t(i)];
            first[i] = QRgba64::fromRgba64(quint16(m_fmt.encode(l.r) << s), quint16(m_fmt.encode(l.g) << s),
                                           quint16(m_fmt.encode(l.b) << s), 0xffff);
        }
        for (int y = y0 + 1; y < y1; ++y)
            std::memcpy(reinterpret_cast<QRgba64 *>(m_image.scanLine(y)) + x0, first, size_t(n) * 8);
    }
}

void Canvas::setPixel(int x, int y, const Level &l)
{
    if (x < 0 || y < 0 || x >= width() || y >= height())
        return;
    fillCodes(QRect(x, y, 1, 1), m_fmt.encode(l.r), m_fmt.encode(l.g), m_fmt.encode(l.b));
}

void Canvas::codesAt(int x, int y, int &r, int &g, int &b) const { readCodes(m_image, m_fmt, x, y, r, g, b); }

void readCodes(const QImage &img, const SignalFormat &fmt, int x, int y, int &r, int &g, int &b)
{
    r = g = b = 0;
    if (x < 0 || y < 0 || x >= img.width() || y >= img.height())
        return;
    if (img.depth() == 64) {
        const auto *line = reinterpret_cast<const QRgba64 *>(img.constScanLine(y));
        const int s = fmt.containerShift();
        r = line[x].red() >> s;
        g = line[x].green() >> s;
        b = line[x].blue() >> s;
    } else {
        const QRgb px = img.pixel(x, y);
        r = qRed(px);
        g = qGreen(px);
        b = qBlue(px);
    }
}

QImage toDisplayImage(const QImage &img, const SignalFormat &fmt, bool expandNarrow)
{
    // Build a lookup from container value to 8-bit display value.
    const bool deep = img.depth() == 64;
    const int levels = deep ? 65536 : 256;
    std::vector<quint8> lut(static_cast<size_t>(levels));
    const int s = fmt.containerShift();
    for (int v = 0; v < levels; ++v) {
        const int code = deep ? (v >> s) : v;
        double out;
        if (expandNarrow && fmt.range == Range::Narrow)
            out = fmt.decode(code) * 255.0;
        else
            out = double(code) / double(fmt.maxCode()) * 255.0;
        lut[size_t(v)] = quint8(std::clamp(int(std::lround(out)), 0, 255));
    }
    QImage out(img.size(), QImage::Format_RGB32);
    for (int y = 0; y < img.height(); ++y) {
        auto *dst = reinterpret_cast<quint32 *>(out.scanLine(y));
        if (deep) {
            const auto *src = reinterpret_cast<const QRgba64 *>(img.constScanLine(y));
            for (int x = 0; x < img.width(); ++x)
                dst[x] = qRgb(lut[src[x].red()], lut[src[x].green()], lut[src[x].blue()]);
        } else {
            const auto *src = reinterpret_cast<const quint32 *>(img.constScanLine(y));
            for (int x = 0; x < img.width(); ++x)
                dst[x] = qRgb(lut[qRed(src[x])], lut[qGreen(src[x])], lut[qBlue(src[x])]);
        }
    }
    return out;
}

} // namespace bars
