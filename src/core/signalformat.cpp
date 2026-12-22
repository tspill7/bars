#include "signalformat.h"

#include <algorithm>
#include <cmath>

namespace bars {

static int roundHalfUp(double v) { return int(std::floor(v + 0.5)); }

int SignalFormat::blackCode() const
{
    return range == Range::Narrow ? (16 << (bits - 8)) : 0;
}

int SignalFormat::whiteCode() const
{
    return range == Range::Narrow ? (235 << (bits - 8)) : maxCode();
}

int SignalFormat::minAllowedCode() const
{
    // Narrow range reserves the lowest and highest codes (0-3 and 1020-1023 in 10-bit)
    // for timing references, so picture content never uses them.
    return range == Range::Narrow ? (1 << (bits - 8)) : 0;
}

int SignalFormat::maxAllowedCode() const
{
    return range == Range::Narrow ? maxCode() - (1 << (bits - 8)) : maxCode();
}

int SignalFormat::encode(double level) const
{
    const double code = blackCode() + level * (whiteCode() - blackCode());
    return std::clamp(roundHalfUp(code), minAllowedCode(), maxAllowedCode());
}

double SignalFormat::decode(int code) const
{
    return double(code - blackCode()) / double(whiteCode() - blackCode());
}

bool SignalFormat::clips(double level) const
{
    const double code = blackCode() + level * (whiteCode() - blackCode());
    const int c = roundHalfUp(code);
    return c < minAllowedCode() || c > maxAllowedCode();
}

QColor SignalFormat::codeColor(const Level &l, double alpha) const
{
    const int r = encode(l.r), g = encode(l.g), b = encode(l.b);
    if (bits <= 8) {
        QColor c(r, g, b);
        c.setAlphaF(float(std::clamp(alpha, 0.0, 1.0)));
        return c;
    }
    const int s = containerShift();
    return QColor::fromRgba64(quint16(r << s), quint16(g << s), quint16(b << s),
                              quint16(std::lround(std::clamp(alpha, 0.0, 1.0) * 65535.0)));
}

QString SignalFormat::describe() const
{
    return QStringLiteral("%1 · %2 · %3-bit").arg(colorimetryName(colorimetry), rangeName(range)).arg(bits);
}

void lumaCoefficients(Colorimetry c, double &kr, double &kb)
{
    switch (c) {
    case Colorimetry::BT709: kr = 0.2126; kb = 0.0722; break;
    case Colorimetry::BT2020: kr = 0.2627; kb = 0.0593; break;
    case Colorimetry::BT601: kr = 0.299; kb = 0.114; break;
    }
}

YCbCr toYCbCr(const Level &l, const SignalFormat &fmt)
{
    double kr, kb;
    lumaCoefficients(fmt.colorimetry, kr, kb);
    const double kg = 1.0 - kr - kb;
    const double y = kr * l.r + kg * l.g + kb * l.b;
    const double cb = (l.b - y) / (2.0 * (1.0 - kb));
    const double cr = (l.r - y) / (2.0 * (1.0 - kr));
    YCbCr out;
    if (fmt.range == Range::Narrow) {
        const int sh = fmt.bits - 8;
        out.y = roundHalfUp((16 << sh) + y * (219 << sh));
        out.cb = roundHalfUp((128 << sh) + cb * (224 << sh));
        out.cr = roundHalfUp((128 << sh) + cr * (224 << sh));
    } else {
        const double m = fmt.maxCode();
        const double mid = double(1 << (fmt.bits - 1));
        out.y = roundHalfUp(y * m);
        out.cb = roundHalfUp(mid + cb * m);
        out.cr = roundHalfUp(mid + cr * m);
    }
    const int lo = fmt.minAllowedCode(), hi = fmt.maxAllowedCode();
    out.y = std::clamp(out.y, lo, hi);
    out.cb = std::clamp(out.cb, lo, hi);
    out.cr = std::clamp(out.cr, lo, hi);
    return out;
}

YCbCr codesToYCbCr(int r, int g, int b, const SignalFormat &fmt)
{
    return toYCbCr(Level{fmt.decode(r), fmt.decode(g), fmt.decode(b)}, fmt);
}

QString colorimetryId(Colorimetry c)
{
    switch (c) {
    case Colorimetry::BT709: return QStringLiteral("bt709");
    case Colorimetry::BT2020: return QStringLiteral("bt2020");
    case Colorimetry::BT601: return QStringLiteral("bt601");
    }
    return QStringLiteral("bt709");
}

QString colorimetryName(Colorimetry c)
{
    switch (c) {
    case Colorimetry::BT709: return QStringLiteral("BT.709");
    case Colorimetry::BT2020: return QStringLiteral("BT.2020");
    case Colorimetry::BT601: return QStringLiteral("BT.601");
    }
    return QStringLiteral("BT.709");
}

Colorimetry colorimetryFromId(const QString &id)
{
    if (id == QLatin1String("bt2020")) return Colorimetry::BT2020;
    if (id == QLatin1String("bt601")) return Colorimetry::BT601;
    return Colorimetry::BT709;
}

QString rangeId(Range r) { return r == Range::Full ? QStringLiteral("full") : QStringLiteral("narrow"); }
QString rangeName(Range r) { return r == Range::Full ? QStringLiteral("Full range") : QStringLiteral("Narrow range"); }
Range rangeFromId(const QString &id) { return id == QLatin1String("full") ? Range::Full : Range::Narrow; }

} // namespace bars
