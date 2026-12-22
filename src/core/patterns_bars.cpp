// Colour bar patterns: SMPTE RP 219 HD bars and full-height (EBU style) bars.
//
// RP 219 geometry and values follow SMPTE RP 219-2002 (reaffirmed 2008), "High-Definition,
// Standard-Definition Compatible Color Bar Signal", using the recommended 1920-sample widths
// (Table C.1) and the I/Q component values given in IRE. Other frame sizes are scaled
// proportionally from the 1920x1080 layout.

#include "pattern.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace bars {
namespace {

struct Cell {
    QRect rect;
    Level level;
    QString key;
    QString label;
    bool ramp = false;
};

// RP 219 sub-pattern *2 / *3 component values (R'G'B' as fractions of 100%).
const Level kPlusI{0.412545, 0.166946, 0.0};
const Level kMinusI{0.0, 0.245600, 0.412545};
const Level kPlusQ{0.253605, 0.0, 0.470286};

QRect refRect(int x0, int x1, int y0, int y1, QSize s)
{
    const int X0 = px::scaleEdge(x0, 1920, s.width());
    const int X1 = px::scaleEdge(x1, 1920, s.width());
    const int Y0 = px::scaleEdge(y0, 1080, s.height());
    const int Y1 = px::scaleEdge(y1, 1080, s.height());
    return QRect(X0, Y0, X1 - X0, Y1 - Y0);
}

class Rp219Pattern : public Pattern
{
public:
    QString id() const override { return QStringLiteral("smpte_rp219"); }
    QString name() const override { return QStringLiteral("SMPTE HD bars (RP 219)"); }
    QString category() const override { return QStringLiteral("Colour bars"); }

    Schema schema() const override
    {
        Schema s;
        PropDef amp = enumProp(QStringLiteral("amplitude"), QStringLiteral("Bar amplitude"), QStringLiteral("75"),
                               {QStringLiteral("75"), QStringLiteral("100")},
                               {QStringLiteral("75% (standard)"), QStringLiteral("100%")});
        amp.help = QStringLiteral("75% bars stay within legal limits. 100% bars test the extremes.");
        s << amp;
        PropDef s2 = enumProp(QStringLiteral("sub2"), QStringLiteral("Box *2 (row 2, left)"), QStringLiteral("minusI"),
                              {QStringLiteral("white75"), QStringLiteral("white100"), QStringLiteral("plusI"),
                               QStringLiteral("minusI")},
                              {QStringLiteral("75% white"), QStringLiteral("100% white"), QStringLiteral("+I signal"),
                               QStringLiteral("−I signal")});
        s2.level = Operator;
        s2.help = QStringLiteral("RP 219 option. Choosing −I forces +Q in box *3, as the standard requires.");
        s << s2;
        PropDef s3 = enumProp(QStringLiteral("sub3"), QStringLiteral("Box *3 (row 3, left)"), QStringLiteral("plusQ"),
                              {QStringLiteral("black"), QStringLiteral("plusQ")},
                              {QStringLiteral("0% black"), QStringLiteral("+Q signal")});
        s3.level = Operator;
        s3.help = QStringLiteral("RP 219 option. +Q must be paired with −I in box *2.");
        s << s3;
        PropDef g1 = numberProp(QStringLiteral("side1"), QStringLiteral("Upper sidebar level"), 40, 0, 100, 1,
                                QStringLiteral("%"));
        g1.level = Engineer;
        g1.help = QStringLiteral("Sub-pattern *1. The standard default is 40% grey.");
        s << g1;
        PropDef g4 = numberProp(QStringLiteral("side4"), QStringLiteral("Lower sidebar level"), 15, 0, 100, 1,
                                QStringLiteral("%"));
        g4.level = Engineer;
        g4.help = QStringLiteral("Sub-pattern *4. The standard default is 15% grey.");
        s << g4;
        return s;
    }

    // Applies the RP 219 rule that −I and +Q are always selected together.
    static void normalise(QString &sub2, QString &sub3)
    {
        if (sub2 == QLatin1String("minusI"))
            sub3 = QStringLiteral("plusQ");
        else if (sub3 == QLatin1String("plusQ"))
            sub2 = QStringLiteral("minusI");
    }

    std::vector<Cell> layout(QSize s, const QVariantMap &p) const
    {
        const double a = str(p, QStringLiteral("amplitude")) == QLatin1String("100") ? 1.0 : 0.75;
        const QString ap = a == 1.0 ? QStringLiteral("100%") : QStringLiteral("75%");
        QString sub2 = str(p, QStringLiteral("sub2"), QStringLiteral("minusI"));
        QString sub3 = str(p, QStringLiteral("sub3"), QStringLiteral("plusQ"));
        normalise(sub2, sub3);
        const double side1 = num(p, QStringLiteral("side1"), 40) / 100.0;
        const double side4 = num(p, QStringLiteral("side4"), 15) / 100.0;

        std::vector<Cell> c;
        // Pattern 1: 7/12 of the height. Sidebars 240, bars 206/206/206/204/206/206/206.
        const int y0 = 0, y1 = 630, y2 = 720, y3 = 810, y4 = 1080;
        const int bx[] = {240, 446, 652, 858, 1062, 1268, 1474, 1680};
        const Level bars[7] = {Level::grey(a), {a, a, 0}, {0, a, a}, {0, a, 0}, {a, 0, a}, {a, 0, 0}, {0, 0, a}};
        const char *names[7] = {"White", "Yellow", "Cyan", "Green", "Magenta", "Red", "Blue"};
        const QString sideLabel1 = QStringLiteral("%1% grey sidebar").arg(side1 * 100, 0, 'g', 3);
        c.push_back({refRect(0, 240, y0, y1, s), Level::grey(side1), QStringLiteral("rp219.side1"), sideLabel1});
        for (int i = 0; i < 7; ++i)
            c.push_back({refRect(bx[i], bx[i + 1], y0, y1, s), bars[i], QStringLiteral("rp219.bars"),
                         QStringLiteral("%1 %2").arg(ap, QLatin1String(names[i]))});
        c.push_back({refRect(1680, 1920, y0, y1, s), Level::grey(side1), QStringLiteral("rp219.side1"), sideLabel1});

        // Pattern 2: 100% cyan | *2 | 75% white | 100% blue
        Level l2;
        QString k2, n2;
        if (sub2 == QLatin1String("white100")) {
            l2 = Level::grey(1.0); k2 = QStringLiteral("rp219.sub2white"); n2 = QStringLiteral("100% white (*2)");
        } else if (sub2 == QLatin1String("plusI")) {
            l2 = kPlusI; k2 = QStringLiteral("rp219.iq"); n2 = QStringLiteral("+I signal (*2)");
        } else if (sub2 == QLatin1String("minusI")) {
            l2 = kMinusI; k2 = QStringLiteral("rp219.iq"); n2 = QStringLiteral("−I signal (*2)");
        } else {
            l2 = Level::grey(0.75); k2 = QStringLiteral("rp219.sub2white"); n2 = QStringLiteral("75% white (*2)");
        }
        c.push_back({refRect(0, 240, y1, y2, s), {0, 1, 1}, QStringLiteral("rp219.full"), QStringLiteral("100% Cyan")});
        c.push_back({refRect(240, 446, y1, y2, s), l2, k2, n2});
        c.push_back({refRect(446, 1680, y1, y2, s), Level::grey(a), QStringLiteral("rp219.white75"),
                     QStringLiteral("%1 white").arg(ap)});
        c.push_back({refRect(1680, 1920, y1, y2, s), {0, 0, 1}, QStringLiteral("rp219.full"), QStringLiteral("100% Blue")});

        // Pattern 3: 100% yellow | *3 | Y ramp 0..100% | 100% red
        const bool plusQ = sub3 == QLatin1String("plusQ");
        c.push_back({refRect(0, 240, y2, y3, s), {1, 1, 0}, QStringLiteral("rp219.full"), QStringLiteral("100% Yellow")});
        c.push_back({refRect(240, 446, y2, y3, s), plusQ ? kPlusQ : Level::grey(0.0),
                     plusQ ? QStringLiteral("rp219.iq") : QStringLiteral("rp219.black"),
                     plusQ ? QStringLiteral("+Q signal (*3)") : QStringLiteral("0% black (*3)")});
        Cell ramp{refRect(446, 1680, y2, y3, s), Level::grey(0), QStringLiteral("rp219.ramp"),
                  QStringLiteral("Luma ramp 0–100%"), true};
        c.push_back(ramp);
        c.push_back({refRect(1680, 1920, y2, y3, s), {1, 0, 0}, QStringLiteral("rp219.full"), QStringLiteral("100% Red")});

        // Pattern 4: 15% grey | black 308 | white 412 | black 170 | PLUGE -2/0/+2/0/+4 | black 206 | 15% grey
        const QString sideLabel4 = QStringLiteral("%1% grey sidebar").arg(side4 * 100, 0, 'g', 3);
        c.push_back({refRect(0, 240, y3, y4, s), Level::grey(side4), QStringLiteral("rp219.side4"), sideLabel4});
        c.push_back({refRect(240, 548, y3, y4, s), Level::grey(0), QStringLiteral("rp219.black"), QStringLiteral("0% black")});
        c.push_back({refRect(548, 960, y3, y4, s), Level::grey(1.0), QStringLiteral("rp219.white100"),
                     QStringLiteral("100% white")});
        c.push_back({refRect(960, 1130, y3, y4, s), Level::grey(0), QStringLiteral("rp219.black"), QStringLiteral("0% black")});
        c.push_back({refRect(1130, 1198, y3, y4, s), Level::grey(-0.02), QStringLiteral("rp219.pluge"),
                     QStringLiteral("PLUGE −2%")});
        c.push_back({refRect(1198, 1268, y3, y4, s), Level::grey(0), QStringLiteral("rp219.pluge"),
                     QStringLiteral("PLUGE 0% (black)")});
        c.push_back({refRect(1268, 1336, y3, y4, s), Level::grey(0.02), QStringLiteral("rp219.pluge"),
                     QStringLiteral("PLUGE +2%")});
        c.push_back({refRect(1336, 1406, y3, y4, s), Level::grey(0), QStringLiteral("rp219.pluge"),
                     QStringLiteral("PLUGE 0% (black)")});
        c.push_back({refRect(1406, 1474, y3, y4, s), Level::grey(0.04), QStringLiteral("rp219.pluge"),
                     QStringLiteral("PLUGE +4%")});
        c.push_back({refRect(1474, 1680, y3, y4, s), Level::grey(0), QStringLiteral("rp219.black"), QStringLiteral("0% black")});
        c.push_back({refRect(1680, 1920, y3, y4, s), Level::grey(side4), QStringLiteral("rp219.side4"), sideLabel4});
        return c;
    }

    void render(Canvas &canvas, const QVariantMap &props) const override
    {
        for (const Cell &cell : layout(canvas.size(), props)) {
            if (!cell.ramp) {
                canvas.fill(cell.rect, cell.level);
                continue;
            }
            const int w = cell.rect.width();
            std::vector<Level> row(static_cast<size_t>(std::max(0, w)));
            for (int i = 0; i < w; ++i)
                row[size_t(i)] = Level::grey(w > 1 ? double(i) / double(w - 1) : 0.0);
            canvas.setRowLevels(cell.rect.top(), cell.rect.bottom() + 1, cell.rect.left(), row);
        }
    }

    QVector<Region> regions(QSize size, const QVariantMap &props) const override
    {
        QVector<Region> out;
        for (const Cell &cell : layout(size, props))
            out.push_back({cell.key, cell.label, cell.rect, true});
        return out;
    }
};

class FullFieldBarsPattern : public Pattern
{
public:
    QString id() const override { return QStringLiteral("bars_full"); }
    QString name() const override { return QStringLiteral("Full-height bars (EBU)"); }
    QString category() const override { return QStringLiteral("Colour bars"); }

    Schema schema() const override
    {
        Schema s;
        PropDef preset = enumProp(QStringLiteral("preset"), QStringLiteral("Bar set"), QStringLiteral("ebu75"),
                                  {QStringLiteral("ebu75"), QStringLiteral("ebu100"), QStringLiteral("smpte75"),
                                   QStringLiteral("custom")},
                                  {QStringLiteral("EBU 100/0/75/0"), QStringLiteral("EBU 100/0/100/0"),
                                   QStringLiteral("75% bars, 75% white"), QStringLiteral("Custom")});
        preset.help = QStringLiteral("Notation: white level / black level / colour amplitude / colour black level.");
        s << preset;
        PropDef amp = numberProp(QStringLiteral("amplitude"), QStringLiteral("Colour amplitude"), 75, 0, 100, 1,
                                 QStringLiteral("%"));
        amp.visibleIf = QStringLiteral("preset=custom");
        amp.level = Operator;
        s << amp;
        PropDef white = numberProp(QStringLiteral("white"), QStringLiteral("White bar level"), 100, 0, 100, 1,
                                   QStringLiteral("%"));
        white.visibleIf = QStringLiteral("preset=custom");
        white.level = Operator;
        s << white;
        PropDef black = boolProp(QStringLiteral("blackBar"), QStringLiteral("Include black bar"), true);
        black.visibleIf = QStringLiteral("preset=custom");
        black.level = Operator;
        s << black;
        return s;
    }

    void resolve(const QVariantMap &p, double &amp, double &white, bool &black) const
    {
        const QString preset = str(p, QStringLiteral("preset"), QStringLiteral("ebu75"));
        if (preset == QLatin1String("ebu75")) { amp = 0.75; white = 1.0; black = true; }
        else if (preset == QLatin1String("ebu100")) { amp = 1.0; white = 1.0; black = true; }
        else if (preset == QLatin1String("smpte75")) { amp = 0.75; white = 0.75; black = false; }
        else {
            amp = num(p, QStringLiteral("amplitude"), 75) / 100.0;
            white = num(p, QStringLiteral("white"), 100) / 100.0;
            black = flag(p, QStringLiteral("blackBar"), true);
        }
    }

    std::vector<Cell> layout(QSize s, const QVariantMap &p) const
    {
        double a, w;
        bool blk;
        resolve(p, a, w, blk);
        std::vector<std::pair<Level, QString>> list = {
            {Level::grey(w), QStringLiteral("White")}, {{a, a, 0}, QStringLiteral("Yellow")},
            {{0, a, a}, QStringLiteral("Cyan")},       {{0, a, 0}, QStringLiteral("Green")},
            {{a, 0, a}, QStringLiteral("Magenta")},    {{a, 0, 0}, QStringLiteral("Red")},
            {{0, 0, a}, QStringLiteral("Blue")}};
        if (blk)
            list.push_back({Level::grey(0), QStringLiteral("Black")});
        std::vector<Cell> c;
        const int n = int(list.size());
        for (int i = 0; i < n; ++i) {
            const int x0 = px::scaleEdge(i, n, s.width());
            const int x1 = px::scaleEdge(i + 1, n, s.width());
            const double lvl = i == 0 ? w : (list[size_t(i)].second == QLatin1String("Black") ? 0.0 : a);
            const QString label = QStringLiteral("%1% %2").arg(lvl * 100, 0, 'g', 3).arg(list[size_t(i)].second);
            c.push_back({QRect(x0, 0, x1 - x0, s.height()), list[size_t(i)].first, QStringLiteral("ffbars.bar"), label});
        }
        return c;
    }

    void render(Canvas &canvas, const QVariantMap &props) const override
    {
        for (const Cell &cell : layout(canvas.size(), props))
            canvas.fill(cell.rect, cell.level);
    }

    QVector<Region> regions(QSize size, const QVariantMap &props) const override
    {
        QVector<Region> out;
        for (const Cell &cell : layout(size, props))
            out.push_back({cell.key, cell.label, cell.rect, true});
        return out;
    }
};

} // namespace

void registerBarsPatterns(QVector<const Pattern *> &list)
{
    static Rp219Pattern rp219;
    static FullFieldBarsPattern full;
    list << &rp219 << &full;
}

} // namespace bars
