#pragma once

#include <QColor>
#include <QString>

namespace bars {

// Colour matrix / primaries family used to describe the signal.
enum class Colorimetry { BT709, BT2020, BT601 };

// Narrow ("video", "legal") range puts black at 16 and white at 235 (8-bit),
// leaving headroom for sub-black and super-white. Full range uses every code.
enum class Range { Narrow, Full };

// A signal level in gamma-encoded R'G'B'. 0.0 = reference black, 1.0 = 100% white.
// Values below 0 (sub-black, e.g. PLUGE -2%) and above 1 (super-white) are allowed;
// whether they survive depends on the output range.
struct Level {
    double r = 0.0, g = 0.0, b = 0.0;
    static Level grey(double v) { return {v, v, v}; }
    static Level fromPercent(double r, double g, double b) { return {r / 100.0, g / 100.0, b / 100.0}; }
    bool operator==(const Level &o) const { return r == o.r && g == o.g && b == o.b; }
};

struct YCbCr {
    int y = 0, cb = 0, cr = 0;
};

struct SignalFormat {
    Colorimetry colorimetry = Colorimetry::BT709;
    Range range = Range::Narrow;
    int bits = 10; // 8, 10, 12 or 16

    int maxCode() const { return (1 << bits) - 1; }
    int blackCode() const;      // code for 0% level
    int whiteCode() const;      // code for 100% level
    int minAllowedCode() const; // excludes reserved timing codes in narrow range
    int maxAllowedCode() const;

    // Level -> code value (rounded, clamped to the allowed range).
    int encode(double level) const;
    // Code value -> level.
    double decode(int code) const;
    // True if this level cannot be represented and will clip (e.g. -2% in full range).
    bool clips(double level) const;

    // Storage container: 8-bit formats use 8-bit images, deeper formats use 16-bit
    // images with the code value MSB-aligned (e.g. 10-bit code << 6).
    int containerBits() const { return bits <= 8 ? 8 : 16; }
    int containerShift() const { return bits <= 8 ? 0 : 16 - bits; }
    QColor codeColor(const Level &l, double alpha = 1.0) const;

    QString describe() const; // e.g. "BT.709 · Narrow range · 10-bit"
    bool operator==(const SignalFormat &o) const
    {
        return colorimetry == o.colorimetry && range == o.range && bits == o.bits;
    }
    bool operator!=(const SignalFormat &o) const { return !(*this == o); }
};

void lumaCoefficients(Colorimetry c, double &kr, double &kb);
// Y'CbCr code values for a level, computed from the level (not from rounded R'G'B' codes),
// matching the way SMPTE/ITU tables are derived.
YCbCr toYCbCr(const Level &l, const SignalFormat &fmt);
// Y'CbCr code values from R'G'B' code values in the given format.
YCbCr codesToYCbCr(int r, int g, int b, const SignalFormat &fmt);

QString colorimetryId(Colorimetry c);
QString colorimetryName(Colorimetry c);
Colorimetry colorimetryFromId(const QString &id);
QString rangeId(Range r);
QString rangeName(Range r);
Range rangeFromId(const QString &id);

} // namespace bars
