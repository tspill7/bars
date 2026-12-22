// Level patterns: greyscale steps, ramps, PLUGE & clipping, full-field colour.

#include "pattern.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace bars {
namespace {

QString pct(double level, bool sign = false)
{
    const double v = level * 100.0;
    QString s = QString::number(v, 'f', std::fabs(v - std::round(v)) < 1e-6 ? 0 : 1);
    if (sign && v > 0)
        s.prepend(QLatin1Char('+'));
    if (v < 0)
        s.replace(QLatin1Char('-'), QChar(0x2212));
    return s + QLatin1Char('%');
}

// ---------------------------------------------------------------- Greyscale steps
class GreyscalePattern : public Pattern
{
public:
    QString id() const override { return QStringLiteral("greyscale"); }
    QString name() const override { return QStringLiteral("Greyscale steps"); }
    QString category() const override { return QStringLiteral("Levels"); }

    Schema schema() const override
    {
        Schema s;
        PropDef steps = intProp(QStringLiteral("steps"), QStringLiteral("Number of steps"), 11, 2, 32);
        steps.help = QStringLiteral("11 steps gives 0%, 10%, 20% … 100%.");
        s << steps;
        s << enumProp(QStringLiteral("orientation"), QStringLiteral("Direction"), QStringLiteral("horizontal"),
                      {QStringLiteral("horizontal"), QStringLiteral("vertical")},
                      {QStringLiteral("Left to right"), QStringLiteral("Top to bottom")});
        s << boolProp(QStringLiteral("reverse"), QStringLiteral("Reverse (white first)"), false);
        PropDef lo = numberProp(QStringLiteral("low"), QStringLiteral("Darkest step"), 0, -7, 100, 1, QStringLiteral("%"));
        lo.level = Engineer;
        s << lo;
        PropDef hi = numberProp(QStringLiteral("high"), QStringLiteral("Brightest step"), 100, 0, 109, 1, QStringLiteral("%"));
        hi.level = Engineer;
        s << hi;
        return s;
    }

    struct Step { QRect rect; double level; };

    std::vector<Step> layout(QSize s, const QVariantMap &p) const
    {
        const int n = std::max(2, integer(p, QStringLiteral("steps"), 11));
        const bool vertical = str(p, QStringLiteral("orientation")) == QLatin1String("vertical");
        const bool rev = flag(p, QStringLiteral("reverse"));
        const double lo = num(p, QStringLiteral("low"), 0) / 100.0;
        const double hi = num(p, QStringLiteral("high"), 100) / 100.0;
        std::vector<Step> out;
        for (int i = 0; i < n; ++i) {
            const int a = px::scaleEdge(i, n, vertical ? s.height() : s.width());
            const int b = px::scaleEdge(i + 1, n, vertical ? s.height() : s.width());
            const int idx = rev ? (n - 1 - i) : i;
            const double level = lo + (hi - lo) * double(idx) / double(n - 1);
            const QRect r = vertical ? QRect(0, a, s.width(), b - a) : QRect(a, 0, b - a, s.height());
            out.push_back({r, level});
        }
        return out;
    }

    void render(Canvas &c, const QVariantMap &p) const override
    {
        for (const Step &st : layout(c.size(), p))
            c.fill(st.rect, Level::grey(st.level));
    }

    QVector<Region> regions(QSize s, const QVariantMap &p) const override
    {
        QVector<Region> out;
        for (const Step &st : layout(s, p))
            out.push_back({QStringLiteral("greyscale.step"), QStringLiteral("%1 grey").arg(pct(st.level)), st.rect, true});
        return out;
    }
};

// ---------------------------------------------------------------- Ramp
class RampPattern : public Pattern
{
public:
    QString id() const override { return QStringLiteral("ramp"); }
    QString name() const override { return QStringLiteral("Ramp"); }
    QString category() const override { return QStringLiteral("Levels"); }

    Schema schema() const override
    {
        Schema s;
        s << enumProp(QStringLiteral("channel"), QStringLiteral("Ramp"), QStringLiteral("grey"),
                      {QStringLiteral("grey"), QStringLiteral("red"), QStringLiteral("green"), QStringLiteral("blue"),
                       QStringLiteral("stack")},
                      {QStringLiteral("Luma (grey)"), QStringLiteral("Red"), QStringLiteral("Green"),
                       QStringLiteral("Blue"), QStringLiteral("Grey + R + G + B stacked")});
        s << enumProp(QStringLiteral("orientation"), QStringLiteral("Direction"), QStringLiteral("horizontal"),
                      {QStringLiteral("horizontal"), QStringLiteral("vertical")},
                      {QStringLiteral("Left to right"), QStringLiteral("Top to bottom")});
        PropDef steps = intProp(QStringLiteral("steps"), QStringLiteral("Quantise to steps"), 0, 0, 1024);
        steps.help = QStringLiteral("0 = smooth. A number makes a stepped ramp, useful for checking bit depth.");
        steps.level = Operator;
        s << steps;
        s << boolProp(QStringLiteral("dual"), QStringLiteral("Mirror lower half"), false);
        PropDef lo = numberProp(QStringLiteral("from"), QStringLiteral("Start level"), 0, -7, 109, 1, QStringLiteral("%"));
        lo.level = Engineer;
        s << lo;
        PropDef hi = numberProp(QStringLiteral("to"), QStringLiteral("End level"), 100, -7, 109, 1, QStringLiteral("%"));
        hi.level = Engineer;
        s << hi;
        return s;
    }

    static Level channelLevel(const QString &ch, double v)
    {
        if (ch == QLatin1String("red")) return {v, 0, 0};
        if (ch == QLatin1String("green")) return {0, v, 0};
        if (ch == QLatin1String("blue")) return {0, 0, v};
        return Level::grey(v);
    }

    void render(Canvas &c, const QVariantMap &p) const override
    {
        const QString ch = str(p, QStringLiteral("channel"), QStringLiteral("grey"));
        const bool vertical = str(p, QStringLiteral("orientation")) == QLatin1String("vertical");
        const int steps = integer(p, QStringLiteral("steps"), 0);
        const bool dual = flag(p, QStringLiteral("dual"));
        const double from = num(p, QStringLiteral("from"), 0) / 100.0;
        const double to = num(p, QStringLiteral("to"), 100) / 100.0;
        const int W = c.width(), H = c.height();
        const int len = vertical ? H : W;

        auto value = [&](int i, bool reversed) {
            double t = len > 1 ? double(i) / double(len - 1) : 0.0;
            if (steps >= 2)
                t = std::min(double(steps - 1), std::floor(t * steps)) / double(steps - 1);
            if (reversed)
                t = 1.0 - t;
            return from + (to - from) * t;
        };

        QStringList bands;
        if (ch == QLatin1String("stack"))
            bands = {QStringLiteral("grey"), QStringLiteral("red"), QStringLiteral("green"), QStringLiteral("blue")};
        else
            bands = {ch};
        const int nb = int(bands.size()) * (dual ? 2 : 1);

        if (!vertical) {
            for (int b = 0; b < nb; ++b) {
                const QString &bc = bands[b % bands.size()];
                const bool rev = dual && b >= bands.size();
                std::vector<Level> row(static_cast<size_t>(W));
                for (int x = 0; x < W; ++x)
                    row[size_t(x)] = channelLevel(bc, value(x, rev));
                c.setRowLevels(px::scaleEdge(b, nb, H), px::scaleEdge(b + 1, nb, H), row);
            }
        } else {
            for (int b = 0; b < nb; ++b) {
                const QString &bc = bands[b % bands.size()];
                const bool rev = dual && b >= bands.size();
                const int x0 = px::scaleEdge(b, nb, W), x1 = px::scaleEdge(b + 1, nb, W);
                for (int y = 0; y < H; ++y)
                    c.fill(QRect(x0, y, x1 - x0, 1), channelLevel(bc, value(y, rev)));
            }
        }
    }

    QVector<Region> regions(QSize s, const QVariantMap &) const override
    {
        return {{QStringLiteral("ramp.ramp"), QStringLiteral("Ramp"), QRect(QPoint(0, 0), s), true}};
    }
};

// ---------------------------------------------------------------- PLUGE & clipping
class PlugePattern : public Pattern
{
public:
    QString id() const override { return QStringLiteral("pluge"); }
    QString name() const override { return QStringLiteral("PLUGE & clipping"); }
    QString category() const override { return QStringLiteral("Levels"); }

    Schema schema() const override
    {
        Schema s;
        s << boolProp(QStringLiteral("blackSteps"), QStringLiteral("Near-black steps"), true);
        s << boolProp(QStringLiteral("whiteSteps"), QStringLiteral("Near-white steps"), true);
        return s;
    }

    struct Cell { QRect rect; double level; QString key; QString label; };

    std::vector<Cell> layout(QSize s, const QVariantMap &p) const
    {
        const bool bs = flag(p, QStringLiteral("blackSteps"), true);
        const bool ws = flag(p, QStringLiteral("whiteSteps"), true);
        const int W = s.width(), H = s.height();
        int topEnd = H;
        int blackEnd = H;
        if (bs && ws) { topEnd = px::scaleEdge(55, 100, H); blackEnd = px::scaleEdge(775, 1000, H); }
        else if (bs) { topEnd = px::scaleEdge(70, 100, H); blackEnd = H; }
        else if (ws) { topEnd = px::scaleEdge(70, 100, H); blackEnd = topEnd; }

        std::vector<Cell> out;
        out.push_back({QRect(0, 0, W, topEnd), 0.0, QStringLiteral("pluge.field"), QStringLiteral("0% black field")});
        // Three classic PLUGE strips centred in the black field (from 5/12 to 7/12 of the width
        // in alternating strip/gap columns of 1/24 width each).
        const double strips[3] = {-0.02, 0.02, 0.04};
        const int sy0 = px::scaleEdge(15, 100, topEnd), sy1 = px::scaleEdge(85, 100, topEnd);
        for (int i = 0; i < 3; ++i) {
            const int col = 7 + i * 4; // columns of a 24-column grid
            const int x0 = px::scaleEdge(col, 24, W), x1 = px::scaleEdge(col + 2, 24, W);
            out.push_back({QRect(x0, sy0, x1 - x0, sy1 - sy0), strips[i], QStringLiteral("pluge.strip"),
                           QStringLiteral("PLUGE %1").arg(pct(strips[i], true))});
        }
        auto row = [&](int y0, int y1, const std::vector<double> &levels, const QString &key, const QString &what) {
            const int n = int(levels.size());
            for (int i = 0; i < n; ++i) {
                const int x0 = px::scaleEdge(i, n, W), x1 = px::scaleEdge(i + 1, n, W);
                out.push_back({QRect(x0, y0, x1 - x0, y1 - y0), levels[size_t(i)], key,
                               QStringLiteral("%1 %2").arg(what, pct(levels[size_t(i)], levels[size_t(i)] < 0.5))});
            }
        };
        if (bs)
            row(topEnd, blackEnd, {-0.04, -0.02, 0.0, 0.01, 0.02, 0.03, 0.04, 0.06, 0.08}, QStringLiteral("pluge.blacksteps"),
                QStringLiteral("Near-black"));
        if (ws)
            row(blackEnd, H, {0.90, 0.94, 0.96, 0.98, 1.00, 1.02, 1.04, 1.06, 1.09}, QStringLiteral("pluge.whitesteps"),
                QStringLiteral("Near-white"));
        return out;
    }

    void render(Canvas &c, const QVariantMap &p) const override
    {
        for (const Cell &cell : layout(c.size(), p))
            c.fill(cell.rect, Level::grey(cell.level));
    }

    QVector<Region> regions(QSize s, const QVariantMap &p) const override
    {
        QVector<Region> out;
        const auto cells = layout(s, p);
        // Strips first so they win hit-testing over the field behind them.
        for (const Cell &cell : cells)
            if (cell.key != QLatin1String("pluge.field"))
                out.push_back({cell.key, cell.label, cell.rect, true});
        for (const Cell &cell : cells)
            if (cell.key == QLatin1String("pluge.field"))
                out.push_back({cell.key, cell.label, cell.rect, true});
        return out;
    }
};

// ---------------------------------------------------------------- Full-field colour
class FullFieldPattern : public Pattern
{
public:
    QString id() const override { return QStringLiteral("fullfield"); }
    QString name() const override { return QStringLiteral("Full-field colour"); }
    QString category() const override { return QStringLiteral("Levels"); }

    Schema schema() const override
    {
        Schema s;
        s << enumProp(QStringLiteral("colour"), QStringLiteral("Colour"), QStringLiteral("white"),
                      {QStringLiteral("white"), QStringLiteral("black"), QStringLiteral("red"),
                       QStringLiteral("green"), QStringLiteral("blue"), QStringLiteral("cyan"), QStringLiteral("magenta"),
                       QStringLiteral("yellow"), QStringLiteral("custom")},
                      {QStringLiteral("White / grey"), QStringLiteral("Black"), QStringLiteral("Red"),
                       QStringLiteral("Green"), QStringLiteral("Blue"), QStringLiteral("Cyan"), QStringLiteral("Magenta"),
                       QStringLiteral("Yellow"), QStringLiteral("Custom R'G'B'")});
        PropDef amp = numberProp(QStringLiteral("amplitude"), QStringLiteral("Level"), 100, 0, 109, 1, QStringLiteral("%"));
        amp.visibleIf = QStringLiteral("colour=white|red|green|blue|cyan|magenta|yellow");
        s << amp;
        for (const char *k : {"r", "g", "b"}) {
            PropDef c = numberProp(QLatin1String(k), QStringLiteral("%1'").arg(QString(QLatin1String(k)).toUpper()), 50,
                                   -7, 109, 0.1, QStringLiteral("%"));
            c.visibleIf = QStringLiteral("colour=custom");
            c.level = Operator;
            s << c;
        }
        return s;
    }

    Level level(const QVariantMap &p) const
    {
        const QString c = str(p, QStringLiteral("colour"), QStringLiteral("white"));
        const double a = num(p, QStringLiteral("amplitude"), 100) / 100.0;
        if (c == QLatin1String("black")) return Level::grey(0);
        if (c == QLatin1String("white")) return Level::grey(a);
        if (c == QLatin1String("red")) return {a, 0, 0};
        if (c == QLatin1String("green")) return {0, a, 0};
        if (c == QLatin1String("blue")) return {0, 0, a};
        if (c == QLatin1String("cyan")) return {0, a, a};
        if (c == QLatin1String("magenta")) return {a, 0, a};
        if (c == QLatin1String("yellow")) return {a, a, 0};
        return Level::fromPercent(num(p, QStringLiteral("r"), 50), num(p, QStringLiteral("g"), 50),
                                  num(p, QStringLiteral("b"), 50));
    }

    void render(Canvas &c, const QVariantMap &p) const override { c.fillAll(level(p)); }

    QVector<Region> regions(QSize s, const QVariantMap &p) const override
    {
        const Level l = level(p);
        return {{QStringLiteral("fullfield.field"),
                 QStringLiteral("R' %1 · G' %2 · B' %3").arg(pct(l.r), pct(l.g), pct(l.b)),
                 QRect(QPoint(0, 0), s), true}};
    }
};

} // namespace

void registerBasicPatterns(QVector<const Pattern *> &list)
{
    static GreyscalePattern grey;
    static RampPattern ramp;
    static PlugePattern pluge;
    static FullFieldPattern field;
    list << &grey << &ramp << &pluge << &field;
}

} // namespace bars
