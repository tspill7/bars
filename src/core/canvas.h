#pragma once

#include "signalformat.h"

#include <QImage>
#include <QRect>
#include <vector>

namespace bars {

// A picture being rendered at exact code values for one signal format.
// 8-bit formats are stored as RGB32; deeper formats as RGBX64 with MSB-aligned codes.
class Canvas
{
public:
    Canvas(QSize size, const SignalFormat &fmt);

    QImage &image() { return m_image; }
    const QImage &image() const { return m_image; }
    const SignalFormat &format() const { return m_fmt; }
    int width() const { return m_image.width(); }
    int height() const { return m_image.height(); }
    QSize size() const { return m_image.size(); }

    // Exact fills (no anti-aliasing, no blending).
    void fillAll(const Level &l);
    void fill(const QRect &r, const Level &l);
    void fillCodes(const QRect &r, int cr, int cg, int cb);

    // Write one row of levels (length = width) then copy it to rows [y0, y1).
    void setRowLevels(int y0, int y1, const std::vector<Level> &row);
    void setRowLevels(int y0, int y1, int x0, const std::vector<Level> &segment);
    // Per-pixel write (slow path).
    void setPixel(int x, int y, const Level &l);

    // Colour for QPainter use: anti-aliased shapes drawn on image() blend in code space.
    QColor color(const Level &l, double alpha = 1.0) const { return m_fmt.codeColor(l, alpha); }

    // Read back R'G'B' code values at a pixel.
    void codesAt(int x, int y, int &r, int &g, int &b) const;

private:
    QImage m_image;
    SignalFormat m_fmt;
};

// Read code values from any image produced by the renderer.
void readCodes(const QImage &img, const SignalFormat &fmt, int x, int y, int &r, int &g, int &b);

// Convert a rendered image into an 8-bit RGB32 image for on-screen viewing.
// If expandNarrow is set, narrow-range codes are stretched so black/white look correct on a
// computer display (sub-black and super-white then clip, as they would on a monitor).
QImage toDisplayImage(const QImage &img, const SignalFormat &fmt, bool expandNarrow);

} // namespace bars
