// Geometry & resolution patterns: crosshatch, checkerboard, zone plate, LED cabinet map.

#include "pattern.h"

#include <algorithm>
#include <QPainter>
#include <QPainterPath>
#include <cmath>
#include <vector>

namespace bars {
namespace {

constexpr double kPi = 3.14159265358979323846;

// ---------------------------------------------------------------- Crosshatch / grid
class CrosshatchPattern : public Pattern
{
public:
    QString id() const override { return QStringLiteral("crosshatch"); }
    QString name() const override { return QStringLiteral("Crosshatch & geometry"); }
    QString category() const override { return QStringLiteral("Geometry"); }

    Schema schema() const override
    {
        Schema s;
        PropDef across = intProp(QStringLiteral("cellsAcross"), QStringLiteral("Cells across"), 16, 2, 256);
        across.help = QStringLiteral("Grid squares across the width. Lines are placed outward from the centre.");
        s << across;
        s << enumProp(QStringLiteral("style"), QStringLiteral("Style"), QStringLiteral("lines"),
                      {QStringLiteral("lines"), QStringLiteral("dots")}, {QStringLiteral("Lines"), QStringLiteral("Dots")});
        s << intProp(QStringLiteral("lineWidth"), QStringLiteral("Line width"), 2, 1, 64, QStringLiteral("px"));
        PropDef ll = numberProp(QStringLiteral("lineLevel"), QStringLiteral("Line level"), 100, 0, 109, 1, QStringLiteral("%"));
        ll.level = Operator;
        s << ll;
        PropDef bl = numberProp(QStringLiteral("bgLevel"), QStringLiteral("Background level"), 0, -7, 100, 1, QStringLiteral("%"));
        bl.level = Operator;
        s << bl;
        s << boolProp(QStringLiteral("border"), QStringLiteral("Frame-edge border"), true);
        s << boolProp(QStringLiteral("centreCross"), QStringLiteral("Centre cross"), true);
        s << boolProp(QStringLiteral("circle"), QStringLiteral("Centre circle"), true);
        PropDef cc = boolProp(QStringLiteral("cornerCircles"), QStringLiteral("Corner circles"), false);
        cc.level = Operator;
        s << cc;
        return s;
    }

    void render(Canvas &c, const QVariantMap &p) const override
    {
        const int W = c.width(), H = c.height();
        const int n = std::max(2, integer(p, QStringLiteral("cellsAcross"), 16));
        const int lw = std::max(1, integer(p, QStringLiteral("lineWidth"), 2));
        const Level line = Level::grey(num(p, QStringLiteral("lineLevel"), 100) / 100.0);
        const Level bg = Level::grey(num(p, QStringLiteral("bgLevel"), 0) / 100.0);
        const bool dots = str(p, QStringLiteral("style")) == QLatin1String("dots");
        c.fillAll(bg);

        const double cell = double(W) / double(n);
        std::vector<int> xs, ys;
        for (int k = -n; k <= n; ++k) {
            const double x = W / 2.0 + k * cell;
            if (x >= -0.5 && x <= W + 0.5)
                xs.push_back(std::clamp(int(std::lround(x - lw / 2.0)), 0, W - lw));
            const double y = H / 2.0 + k * cell;
            if (y >= -0.5 && y <= H + 0.5)
                ys.push_back(std::clamp(int(std::lround(y - lw / 2.0)), 0, H - lw));
        }
        if (!dots) {
            for (int x : xs) c.fill(QRect(x, 0, lw, H), line);
            for (int y : ys) c.fill(QRect(0, y, W, lw), line);
        } else {
            const int d = std::max(lw * 2, 2);
            for (int x : xs)
                for (int y : ys)
                    c.fill(QRect(x + lw / 2 - d / 2, y + lw / 2 - d / 2, d, d), line);
        }
        if (flag(p, QStringLiteral("border"), true)) {
            c.fill(QRect(0, 0, W, lw), line);
            c.fill(QRect(0, H - lw, W, lw), line);
            c.fill(QRect(0, 0, lw, H), line);
            c.fill(QRect(W - lw, 0, lw, H), line);
        }
        if (flag(p, QStringLiteral("centreCross"), true)) {
            const int arm = int(std::lround(cell * 0.5));
            const int cx = W / 2 - lw, cy = H / 2 - lw;
            c.fill(QRect(cx, H / 2 - arm, lw * 2, arm * 2), line);
            c.fill(QRect(W / 2 - arm, cy, arm * 2, lw * 2), line);
        }
        const bool circle = flag(p, QStringLiteral("circle"), true);
        const bool corners = flag(p, QStringLiteral("cornerCircles"), false);
        if (circle || corners) {
            QPainter pt(&c.image());
            pt.setRenderHint(QPainter::Antialiasing, true);
            pt.setPen(QPen(c.color(line), lw));
            pt.setBrush(Qt::NoBrush);
            if (circle) {
                const double r = H / 2.0 - lw / 2.0;
                pt.drawEllipse(QPointF(W / 2.0, H / 2.0), r, r);
            }
            if (corners) {
                const double r = H / 6.0;
                for (QPointF pnt : {QPointF(r, r), QPointF(W - r, r), QPointF(r, H - r), QPointF(W - r, H - r)})
                    pt.drawEllipse(pnt, r - lw, r - lw);
            }
        }
    }

    QVector<Region> regions(QSize s, const QVariantMap &) const override
    {
        return {{QStringLiteral("crosshatch.grid"), QStringLiteral("Crosshatch grid"), QRect(QPoint(0, 0), s), false}};
    }
};

// ---------------------------------------------------------------- Checkerboard
class CheckerPattern : public Pattern
{
public:
    QString id() const override { return QStringLiteral("checker"); }
    QString name() const override { return QStringLiteral("Checkerboard"); }
    QString category() const override { return QStringLiteral("Geometry"); }

    Schema schema() const override
    {
        Schema s;
        PropDef cell = intProp(QStringLiteral("cell"), QStringLiteral("Square size"), 1, 1, 1024, QStringLiteral("px"));
        cell.help = QStringLiteral("1 px is the finest detail a display can show. Any scaling turns it into grey mush or moiré.");
        s << cell;
        PropDef a = numberProp(QStringLiteral("levelA"), QStringLiteral("Light squares"), 100, 0, 109, 1, QStringLiteral("%"));
        a.level = Operator;
        s << a;
        PropDef b = numberProp(QStringLiteral("levelB"), QStringLiteral("Dark squares"), 0, -7, 100, 1, QStringLiteral("%"));
        b.level = Operator;
        s << b;
        return s;
    }

    void render(Canvas &c, const QVariantMap &p) const override
    {
        const int cell = std::max(1, integer(p, QStringLiteral("cell"), 1));
        const Level a = Level::grey(num(p, QStringLiteral("levelA"), 100) / 100.0);
        const Level b = Level::grey(num(p, QStringLiteral("levelB"), 0) / 100.0);
        const int W = c.width(), H = c.height();
        std::vector<Level> even(static_cast<size_t>(W)), odd(static_cast<size_t>(W));
        for (int x = 0; x < W; ++x) {
            const bool on = ((x / cell) % 2) == 0;
            even[size_t(x)] = on ? a : b;
            odd[size_t(x)] = on ? b : a;
        }
        for (int y = 0, row = 0; y < H; y += cell, ++row)
            c.setRowLevels(y, std::min(H, y + cell), (row % 2) ? odd : even);
    }

    QVector<Region> regions(QSize s, const QVariantMap &) const override
    {
        return {{QStringLiteral("checker.field"), QStringLiteral("Checkerboard"), QRect(QPoint(0, 0), s), true}};
    }
};

// ---------------------------------------------------------------- Zone plate
class ZonePlatePattern : public Pattern
{
public:
    QString id() const override { return QStringLiteral("zoneplate"); }
    QString name() const override { return QStringLiteral("Zone plate"); }
    QString category() const override { return QStringLiteral("Geometry"); }

    Schema schema() const override
    {
        Schema s;
        s << enumProp(QStringLiteral("type"), QStringLiteral("Type"), QStringLiteral("circular"),
                      {QStringLiteral("circular"), QStringLiteral("horizontal"), QStringLiteral("vertical")},
                      {QStringLiteral("Circular"), QStringLiteral("Horizontal sweep"), QStringLiteral("Vertical sweep")});
        PropDef f = numberProp(QStringLiteral("maxFreq"), QStringLiteral("Frequency at edge"), 50, 5, 100, 1,
                               QStringLiteral("% of Nyquist"));
        f.help = QStringLiteral("100% reaches the finest detail the pixel grid can carry (one line on, one line off).");
        f.level = Operator;
        s << f;
        PropDef a = numberProp(QStringLiteral("amplitude"), QStringLiteral("Contrast"), 100, 0, 100, 1, QStringLiteral("%"));
        a.level = Operator;
        s << a;
        return s;
    }

    void render(Canvas &c, const QVariantMap &p) const override
    {
        const int W = c.width(), H = c.height();
        const QString type = str(p, QStringLiteral("type"), QStringLiteral("circular"));
        const double fmax = 0.5 * num(p, QStringLiteral("maxFreq"), 50) / 100.0; // cycles per pixel
        const double amp = num(p, QStringLiteral("amplitude"), 100) / 100.0;
        const double cx = (W - 1) / 2.0, cy = (H - 1) / 2.0;
        std::vector<Level> row(static_cast<size_t>(W));
        if (type == QLatin1String("circular")) {
            const double R = std::min(W, H) / 2.0;
            const double k = kPi * fmax / R; // phase = k r^2 gives frequency fmax at radius R
            for (int y = 0; y < H; ++y) {
                const double dy = y - cy;
                for (int x = 0; x < W; ++x) {
                    const double dx = x - cx;
                    row[size_t(x)] = Level::grey(0.5 + 0.5 * amp * std::cos(k * (dx * dx + dy * dy)));
                }
                c.setRowLevels(y, y + 1, row);
            }
        } else if (type == QLatin1String("horizontal")) {
            const double k = kPi * fmax / W; // frequency rises linearly from 0 at the left edge
            for (int x = 0; x < W; ++x)
                row[size_t(x)] = Level::grey(0.5 + 0.5 * amp * std::cos(k * double(x) * double(x)));
            c.setRowLevels(0, H, row);
        } else {
            const double k = kPi * fmax / H;
            for (int y = 0; y < H; ++y)
                c.fill(QRect(0, y, W, 1), Level::grey(0.5 + 0.5 * amp * std::cos(k * double(y) * double(y))));
        }
    }

    QVector<Region> regions(QSize s, const QVariantMap &) const override
    {
        return {{QStringLiteral("zoneplate.field"), QStringLiteral("Zone plate"), QRect(QPoint(0, 0), s), true}};
    }
};

// ---------------------------------------------------------------- LED cabinet map
class LedMapPattern : public Pattern
{
public:
    QString id() const override { return QStringLiteral("ledmap"); }
    QString name() const override { return QStringLiteral("LED cabinet map"); }
    QString category() const override { return QStringLiteral("LED & projection"); }

    Schema schema() const override
    {
        Schema s;
        PropDef w = intProp(QStringLiteral("cabW"), QStringLiteral("Cabinet width"), 192, 8, 4096, QStringLiteral("px"));
        w.help = QStringLiteral("Pixels per LED cabinet (tile), from the panel's spec sheet.");
        s << w;
        s << intProp(QStringLiteral("cabH"), QStringLiteral("Cabinet height"), 192, 8, 4096, QStringLiteral("px"));
        s << enumProp(QStringLiteral("scheme"), QStringLiteral("Fill"), QStringLiteral("greys"),
                      {QStringLiteral("greys"), QStringLiteral("hues"), QStringLiteral("black")},
                      {QStringLiteral("Alternating greys"), QStringLiteral("Colour by column"), QStringLiteral("Black")});
        s << enumProp(QStringLiteral("numbering"), QStringLiteral("Numbering"), QStringLiteral("colrow"),
                      {QStringLiteral("none"), QStringLiteral("colrow"), QStringLiteral("sequential")},
                      {QStringLiteral("None"), QStringLiteral("Column . Row"), QStringLiteral("Sequential")});
        s << boolProp(QStringLiteral("outline"), QStringLiteral("Cabinet outlines"), true);
        s << boolProp(QStringLiteral("diagonals"), QStringLiteral("Diagonals"), true);
        PropDef lw = intProp(QStringLiteral("lineWidth"), QStringLiteral("Line width"), 1, 1, 16, QStringLiteral("px"));
        lw.level = Operator;
        s << lw;
        return s;
    }

    struct Cab { QRect rect; int col; int row; };

    std::vector<Cab> cabs(QSize s, const QVariantMap &p) const
    {
        const int cw = std::max(8, integer(p, QStringLiteral("cabW"), 192));
        const int ch = std::max(8, integer(p, QStringLiteral("cabH"), 192));
        std::vector<Cab> out;
        for (int y = 0, r = 0; y < s.height(); y += ch, ++r)
            for (int x = 0, c = 0; x < s.width(); x += cw, ++c)
                out.push_back({QRect(x, y, std::min(cw, s.width() - x), std::min(ch, s.height() - y)), c, r});
        return out;
    }

    static Level hueLevel(int i)
    {
        // Six 75% primaries/secondaries cycling across columns.
        static const Level set[6] = {{0.75, 0, 0}, {0.75, 0.75, 0}, {0, 0.75, 0}, {0, 0.75, 0.75}, {0, 0, 0.75}, {0.75, 0, 0.75}};
        return set[i % 6];
    }

    void render(Canvas &c, const QVariantMap &p) const override
    {
        const QString scheme = str(p, QStringLiteral("scheme"), QStringLiteral("greys"));
        const QString numbering = str(p, QStringLiteral("numbering"), QStringLiteral("colrow"));
        const int lw = std::max(1, integer(p, QStringLiteral("lineWidth"), 1));
        const auto list = cabs(c.size(), p);
        int cols = 0;
        for (const Cab &cab : list) cols = std::max(cols, cab.col + 1);
        for (const Cab &cab : list) {
            Level fill = Level::grey(0);
            if (scheme == QLatin1String("greys")) fill = Level::grey(((cab.col + cab.row) % 2) ? 0.25 : 0.4);
            else if (scheme == QLatin1String("hues")) fill = hueLevel(cab.col);
            c.fill(cab.rect, fill);
        }
        QPainter pt(&c.image());
        pt.setRenderHint(QPainter::Antialiasing, true);
        pt.setRenderHint(QPainter::TextAntialiasing, true);
        const Level white = Level::grey(1.0);
        for (const Cab &cab : list) {
            if (flag(p, QStringLiteral("diagonals"), true)) {
                pt.setPen(QPen(c.color(Level::grey(0.75)), lw));
                pt.drawLine(QPointF(cab.rect.left(), cab.rect.top()), QPointF(cab.rect.right() + 1, cab.rect.bottom() + 1));
                pt.drawLine(QPointF(cab.rect.right() + 1, cab.rect.top()), QPointF(cab.rect.left(), cab.rect.bottom() + 1));
            }
        }
        if (flag(p, QStringLiteral("outline"), true)) {
            for (const Cab &cab : list) {
                const QRect r = cab.rect;
                c.fill(QRect(r.left(), r.top(), r.width(), lw), white);
                c.fill(QRect(r.left(), r.top(), lw, r.height()), white);
                c.fill(QRect(r.left(), r.bottom() - lw + 1, r.width(), lw), white);
                c.fill(QRect(r.right() - lw + 1, r.top(), lw, r.height()), white);
            }
        }
        if (numbering != QLatin1String("none")) {
            for (const Cab &cab : list) {
                const QString label = numbering == QLatin1String("sequential")
                                          ? QString::number(cab.row * cols + cab.col + 1)
                                          : QStringLiteral("%1.%2").arg(cab.col + 1).arg(cab.row + 1);
                QFont f;
                f.setPixelSize(std::max(8, int(std::min(cab.rect.width(), cab.rect.height()) * 0.22)));
                f.setBold(true);
                pt.setFont(f);
                const QRectF box(cab.rect.center().x() - cab.rect.width() * 0.3, cab.rect.center().y() - f.pixelSize() * 0.7,
                                 cab.rect.width() * 0.6, f.pixelSize() * 1.4);
                pt.setPen(Qt::NoPen);
                pt.setBrush(c.color(Level::grey(0)));
                pt.drawRect(box);
                pt.setPen(c.color(white));
                pt.drawText(box, Qt::AlignCenter, label);
            }
        }
    }

    QVector<Region> regions(QSize s, const QVariantMap &p) const override
    {
        QVector<Region> out;
        const auto list = cabs(s, p);
        if (list.size() > 4000)
            return {{QStringLiteral("ledmap.cabinet"), QStringLiteral("LED cabinets"), QRect(QPoint(0, 0), s), false}};
        for (const Cab &cab : list)
            out.push_back({QStringLiteral("ledmap.cabinet"),
                           QStringLiteral("Cabinet column %1, row %2").arg(cab.col + 1).arg(cab.row + 1), cab.rect, false});
        return out;
    }
};

} // namespace

void registerGeometryPatterns(QVector<const Pattern *> &list)
{
    static CrosshatchPattern cross;
    static CheckerPattern checker;
    static ZonePlatePattern zone;
    static LedMapPattern led;
    list << &cross << &checker << &zone << &led;
}

} // namespace bars
