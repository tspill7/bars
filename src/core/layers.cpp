// Layer types: text, image/logo, box, circle, safe areas, motion bar and the centre motion element.

#include "imagecache.h"
#include "layer.h"

#include <algorithm>
#include <QFontMetricsF>
#include <QPainterPath>
#include <cmath>

namespace bars {
namespace {

constexpr double kPi = 3.14159265358979323846;

PropDef pos(const QString &key, const QString &label, double def)
{
    PropDef p = numberProp(key, label, def, -50, 150, 0.5, QStringLiteral("%"));
    p.group = QStringLiteral("Position");
    return p;
}

PropDef grouped(PropDef p, const QString &group, int level = Basic)
{
    p.group = group;
    p.level = level;
    return p;
}

void drawPlaceholder(QPainter &p, const QRectF &r, const PaintContext &ctx, const QString &text)
{
    if (!ctx.editorHints)
        return;
    p.save();
    QPen pen(ctx.color(QStringLiteral("#808080")), std::max(1.0, r.height() / 60.0), Qt::DashLine);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawRect(r);
    QFont f = ctx.font(QString(), std::max(8.0, r.height() / 8.0), false);
    p.setFont(f);
    p.drawText(r, Qt::AlignCenter | Qt::TextWordWrap, text);
    p.restore();
}

// ---------------------------------------------------------------- Text
class TextLayer : public LayerType
{
public:
    QString id() const override { return QStringLiteral("text"); }
    QString name() const override { return QStringLiteral("Text"); }
    bool canBeChild() const override { return true; }

    Schema schema() const override
    {
        Schema s;
        PropDef t = textProp(QStringLiteral("text"), QStringLiteral("Text"), QStringLiteral("{output}"), true);
        t.help = QStringLiteral("Use {tokens} such as {output}, {format}, {time} or {venue}.");
        t.group = QStringLiteral("Text");
        s << t;
        s << grouped(fontProp(QStringLiteral("font"), QStringLiteral("Font")), QStringLiteral("Text"));
        s << grouped(boolProp(QStringLiteral("bold"), QStringLiteral("Bold"), true), QStringLiteral("Text"));
        PropDef sz = numberProp(QStringLiteral("size"), QStringLiteral("Size"), 6, 0.5, 60, 0.1, QStringLiteral("% of height"));
        sz.group = QStringLiteral("Text");
        s << sz;
        s << grouped(colorProp(QStringLiteral("colour"), QStringLiteral("Colour"), QStringLiteral("brand:text")), QStringLiteral("Text"));
        s << grouped(enumProp(QStringLiteral("align"), QStringLiteral("Align"), QStringLiteral("center"),
                              {QStringLiteral("left"), QStringLiteral("center"), QStringLiteral("right")},
                              {QStringLiteral("Left"), QStringLiteral("Centre"), QStringLiteral("Right")}),
                     QStringLiteral("Text"));
        s << pos(QStringLiteral("x"), QStringLiteral("X"), 50) << pos(QStringLiteral("y"), QStringLiteral("Y"), 50);
        s << grouped(boolProp(QStringLiteral("box"), QStringLiteral("Background box"), true), QStringLiteral("Background"));
        PropDef bc = grouped(colorProp(QStringLiteral("boxColour"), QStringLiteral("Box colour"), QStringLiteral("brand:secondary")),
                             QStringLiteral("Background"));
        bc.visibleIf = QStringLiteral("box");
        s << bc;
        PropDef bo = grouped(numberProp(QStringLiteral("boxOpacity"), QStringLiteral("Box opacity"), 100, 0, 100, 1, QStringLiteral("%")),
                             QStringLiteral("Background"));
        bo.visibleIf = QStringLiteral("box");
        s << bo;
        PropDef pad = grouped(numberProp(QStringLiteral("padding"), QStringLiteral("Padding"), 30, 0, 200, 1, QStringLiteral("% of text")),
                              QStringLiteral("Background"), Operator);
        pad.visibleIf = QStringLiteral("box");
        s << pad;
        PropDef cr = grouped(numberProp(QStringLiteral("corner"), QStringLiteral("Corner rounding"), 0, 0, 100, 1, QStringLiteral("%")),
                             QStringLiteral("Background"), Operator);
        cr.visibleIf = QStringLiteral("box");
        s << cr;
        return s;
    }

    struct Geometry { QRectF text; QRectF box; QFont font; QString string; int flags; };

    Geometry geometry(const QVariantMap &props, const PaintContext &ctx) const
    {
        Geometry g;
        g.string = expandTokens(str(props, QStringLiteral("text")), ctx.tokens);
        const double px = num(props, QStringLiteral("size"), 6) * ctx.unit();
        g.font = ctx.font(str(props, QStringLiteral("font")), px, flag(props, QStringLiteral("bold"), true));
        const QString align = str(props, QStringLiteral("align"), QStringLiteral("center"));
        g.flags = Qt::AlignVCenter | (align == QLatin1String("left") ? Qt::AlignLeft
                                      : align == QLatin1String("right") ? Qt::AlignRight : Qt::AlignHCenter);
        const QFontMetricsF fm(g.font);
        const QSizeF sz = g.string.isEmpty() ? QSizeF(0, fm.height()) : fm.size(0, g.string);
        const QPointF a = ctx.point(num(props, QStringLiteral("x"), 50), num(props, QStringLiteral("y"), 50));
        double left = a.x() - sz.width() / 2.0;
        if (align == QLatin1String("left")) left = a.x();
        else if (align == QLatin1String("right")) left = a.x() - sz.width();
        g.text = QRectF(left, a.y() - sz.height() / 2.0, sz.width(), sz.height());
        const double pad = px * num(props, QStringLiteral("padding"), 30) / 100.0;
        g.box = flag(props, QStringLiteral("box"), true) ? g.text.adjusted(-pad * 1.4, -pad, pad * 1.4, pad) : g.text;
        return g;
    }

    void paint(QPainter &p, const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        const Geometry g = geometry(props, ctx);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        if (flag(props, QStringLiteral("box"), true)) {
            const double r = num(props, QStringLiteral("corner"), 0) / 100.0 * g.box.height() / 2.0;
            p.setPen(Qt::NoPen);
            p.setBrush(ctx.color(str(props, QStringLiteral("boxColour")), num(props, QStringLiteral("boxOpacity"), 100) / 100.0));
            p.drawRoundedRect(g.box, r, r);
        }
        p.setFont(g.font);
        p.setPen(ctx.color(str(props, QStringLiteral("colour"))));
        p.drawText(g.text, g.flags, g.string);
    }

    QRectF bounds(const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        return geometry(props, ctx).box;
    }

    bool animated(const LayerInstance &, const QVariantMap &props) const override
    {
        return hasAnimatedTokens(str(props, QStringLiteral("text")));
    }
};

// ---------------------------------------------------------------- Image / logo
class ImageLayer : public LayerType
{
public:
    QString id() const override { return QStringLiteral("image"); }
    QString name() const override { return QStringLiteral("Logo / image"); }
    bool canBeChild() const override { return true; }

    Schema schema() const override
    {
        Schema s;
        PropDef src = imageProp(QStringLiteral("source"), QStringLiteral("Image"), QStringLiteral("brand:logo"));
        src.help = QStringLiteral("Use the brand kit's logo, or choose a PNG, JPEG or SVG file (it is embedded in the card).");
        src.group = QStringLiteral("Image");
        s << src;
        PropDef h = numberProp(QStringLiteral("height"), QStringLiteral("Height"), 12, 0.5, 200, 0.1, QStringLiteral("% of height"));
        h.group = QStringLiteral("Image");
        s << h;
        s << pos(QStringLiteral("x"), QStringLiteral("X"), 50) << pos(QStringLiteral("y"), QStringLiteral("Y"), 50);
        return s;
    }

    QRectF rect(const QVariantMap &props, const PaintContext &ctx) const
    {
        const QString src = ctx.resolveImage(str(props, QStringLiteral("source")));
        const double h = num(props, QStringLiteral("height"), 12) * ctx.unit();
        const double aspect = ctx.images ? ctx.images->aspect(src) : 1.0;
        const QPointF c = ctx.point(num(props, QStringLiteral("x"), 50), num(props, QStringLiteral("y"), 50));
        return QRectF(c.x() - h * aspect / 2.0, c.y() - h / 2.0, h * aspect, h);
    }

    void paint(QPainter &p, const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        const QRectF r = rect(props, ctx);
        const QString src = ctx.resolveImage(str(props, QStringLiteral("source")));
        // Account for any scaling already on the painter (e.g. inside a pulsing motion element).
        const double scale = std::sqrt(std::fabs(p.worldTransform().determinant()));
        const QImage img = ctx.images ? ctx.images->get(src, int(std::ceil(r.height() * std::max(1.0, scale))), ctx.fmt) : QImage();
        if (img.isNull()) {
            drawPlaceholder(p, r, ctx, src.isEmpty() ? QStringLiteral("No image") : QStringLiteral("Image not found"));
            return;
        }
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.drawImage(r, img);
    }

    QRectF bounds(const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        return rect(props, ctx);
    }
};

// ---------------------------------------------------------------- Box
class BoxLayer : public LayerType
{
public:
    QString id() const override { return QStringLiteral("box"); }
    QString name() const override { return QStringLiteral("Box"); }
    bool canBeChild() const override { return true; }

    Schema schema() const override
    {
        Schema s;
        s << grouped(numberProp(QStringLiteral("width"), QStringLiteral("Width"), 40, 0.1, 200, 0.5, QStringLiteral("% of width")), QStringLiteral("Box"));
        s << grouped(numberProp(QStringLiteral("height"), QStringLiteral("Height"), 12, 0.1, 200, 0.5, QStringLiteral("% of height")), QStringLiteral("Box"));
        s << grouped(colorProp(QStringLiteral("fill"), QStringLiteral("Fill"), QStringLiteral("brand:secondary")), QStringLiteral("Box"));
        s << grouped(numberProp(QStringLiteral("fillOpacity"), QStringLiteral("Fill opacity"), 100, 0, 100, 1, QStringLiteral("%")), QStringLiteral("Box"));
        s << grouped(colorProp(QStringLiteral("outline"), QStringLiteral("Outline"), QStringLiteral("brand:primary")), QStringLiteral("Box"));
        s << grouped(numberProp(QStringLiteral("outlineWidth"), QStringLiteral("Outline width"), 0, 0, 64, 0.5, QStringLiteral("px")), QStringLiteral("Box"));
        s << grouped(numberProp(QStringLiteral("corner"), QStringLiteral("Corner rounding"), 0, 0, 100, 1, QStringLiteral("%")), QStringLiteral("Box"), Operator);
        s << pos(QStringLiteral("x"), QStringLiteral("X"), 50) << pos(QStringLiteral("y"), QStringLiteral("Y"), 50);
        return s;
    }

    QRectF rect(const QVariantMap &props, const PaintContext &ctx) const
    {
        const double w = num(props, QStringLiteral("width"), 40) * ctx.frame.width() / 100.0;
        const double h = num(props, QStringLiteral("height"), 12) * ctx.frame.height() / 100.0;
        const QPointF c = ctx.point(num(props, QStringLiteral("x"), 50), num(props, QStringLiteral("y"), 50));
        return QRectF(c.x() - w / 2, c.y() - h / 2, w, h);
    }

    void paint(QPainter &p, const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        const QRectF r = rect(props, ctx);
        const double rad = num(props, QStringLiteral("corner"), 0) / 100.0 * std::min(r.width(), r.height()) / 2.0;
        const double ow = num(props, QStringLiteral("outlineWidth"), 0);
        p.setRenderHint(QPainter::Antialiasing, rad > 0);
        p.setBrush(ctx.color(str(props, QStringLiteral("fill")), num(props, QStringLiteral("fillOpacity"), 100) / 100.0));
        if (ow > 0) {
            QPen pen(ctx.color(str(props, QStringLiteral("outline"))), ow);
            pen.setJoinStyle(Qt::MiterJoin);
            p.setPen(pen);
        } else {
            p.setPen(Qt::NoPen);
        }
        p.drawRoundedRect(ow > 0 ? r.adjusted(ow / 2, ow / 2, -ow / 2, -ow / 2) : r, rad, rad);
    }

    QRectF bounds(const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        return rect(props, ctx);
    }
};

// ---------------------------------------------------------------- Circle
class CircleLayer : public LayerType
{
public:
    QString id() const override { return QStringLiteral("circle"); }
    QString name() const override { return QStringLiteral("Circle"); }
    bool canBeChild() const override { return true; }
    bool checksOverlap() const override { return false; }

    Schema schema() const override
    {
        Schema s;
        PropDef d = numberProp(QStringLiteral("diameter"), QStringLiteral("Diameter"), 90, 1, 200, 0.5, QStringLiteral("% of height"));
        d.help = QStringLiteral("A true circle shows aspect-ratio errors at a glance: it turns into an oval if the picture is stretched.");
        d.group = QStringLiteral("Circle");
        s << d;
        s << grouped(numberProp(QStringLiteral("lineWidth"), QStringLiteral("Line width"), 3, 0.5, 64, 0.5, QStringLiteral("px")), QStringLiteral("Circle"));
        s << grouped(colorProp(QStringLiteral("colour"), QStringLiteral("Colour"), QStringLiteral("#ffffff")), QStringLiteral("Circle"));
        s << grouped(boolProp(QStringLiteral("crosshair"), QStringLiteral("Crosshair"), false), QStringLiteral("Circle"));
        s << pos(QStringLiteral("x"), QStringLiteral("X"), 50) << pos(QStringLiteral("y"), QStringLiteral("Y"), 50);
        return s;
    }

    void paint(QPainter &p, const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        const QPointF c = ctx.point(num(props, QStringLiteral("x"), 50), num(props, QStringLiteral("y"), 50));
        const double r = num(props, QStringLiteral("diameter"), 90) * ctx.unit() / 2.0;
        const double lw = num(props, QStringLiteral("lineWidth"), 3);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(ctx.color(str(props, QStringLiteral("colour"))), lw));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(c, r - lw / 2, r - lw / 2);
        if (flag(props, QStringLiteral("crosshair"))) {
            p.drawLine(QPointF(c.x() - r, c.y()), QPointF(c.x() + r, c.y()));
            p.drawLine(QPointF(c.x(), c.y() - r), QPointF(c.x(), c.y() + r));
        }
    }

    QRectF bounds(const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        const QPointF c = ctx.point(num(props, QStringLiteral("x"), 50), num(props, QStringLiteral("y"), 50));
        const double r = num(props, QStringLiteral("diameter"), 90) * ctx.unit() / 2.0;
        return QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r);
    }
};

// ---------------------------------------------------------------- Safe areas & aspect markers
class SafeAreaLayer : public LayerType
{
public:
    QString id() const override { return QStringLiteral("safearea"); }
    QString name() const override { return QStringLiteral("Safe areas & aspect"); }
    bool checksOverlap() const override { return false; }

    Schema schema() const override
    {
        Schema s;
        s << grouped(boolProp(QStringLiteral("showAction"), QStringLiteral("Action safe"), true), QStringLiteral("Safe areas"));
        PropDef a = grouped(numberProp(QStringLiteral("action"), QStringLiteral("Action safe size"), 93, 50, 100, 0.5, QStringLiteral("%")),
                            QStringLiteral("Safe areas"), Operator);
        a.help = QStringLiteral("SMPTE ST 2046-1 / EBU R 95: 93% for 16:9.");
        a.visibleIf = QStringLiteral("showAction");
        s << a;
        s << grouped(boolProp(QStringLiteral("showGraphics"), QStringLiteral("Graphics (title) safe"), true), QStringLiteral("Safe areas"));
        PropDef g = grouped(numberProp(QStringLiteral("graphics"), QStringLiteral("Graphics safe size"), 90, 50, 100, 0.5, QStringLiteral("%")),
                            QStringLiteral("Safe areas"), Operator);
        g.help = QStringLiteral("SMPTE ST 2046-1 / EBU R 95: 90% for 16:9.");
        g.visibleIf = QStringLiteral("showGraphics");
        s << g;
        s << grouped(boolProp(QStringLiteral("a43"), QStringLiteral("4:3 markers"), false), QStringLiteral("Aspect markers"));
        s << grouped(boolProp(QStringLiteral("a149"), QStringLiteral("14:9 markers"), false), QStringLiteral("Aspect markers"));
        s << grouped(boolProp(QStringLiteral("a185"), QStringLiteral("1.85:1 markers"), false), QStringLiteral("Aspect markers"));
        s << grouped(boolProp(QStringLiteral("a239"), QStringLiteral("2.39:1 markers"), false), QStringLiteral("Aspect markers"));
        s << grouped(boolProp(QStringLiteral("centreMark"), QStringLiteral("Centre mark"), true), QStringLiteral("Style"));
        s << grouped(boolProp(QStringLiteral("labels"), QStringLiteral("Labels"), true), QStringLiteral("Style"));
        s << grouped(colorProp(QStringLiteral("colour"), QStringLiteral("Colour"), QStringLiteral("#ffffff")), QStringLiteral("Style"));
        s << grouped(intProp(QStringLiteral("lineWidth"), QStringLiteral("Line width"), 2, 1, 32, QStringLiteral("px")), QStringLiteral("Style"));
        return s;
    }

    void paint(QPainter &p, const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        const QRectF f = ctx.frame;
        const int lw = std::max(1, integer(props, QStringLiteral("lineWidth"), 2));
        const QColor col = ctx.color(str(props, QStringLiteral("colour")));
        const bool labels = flag(props, QStringLiteral("labels"), true);
        p.setRenderHint(QPainter::Antialiasing, false);
        QFont font = ctx.font(QString(), std::max(9.0, f.height() * 0.016), false);
        p.setFont(font);

        auto rectFor = [&](double pct) {
            const double w = f.width() * pct / 100.0, h = f.height() * pct / 100.0;
            return QRect(int(std::lround(f.center().x() - w / 2)), int(std::lround(f.center().y() - h / 2)),
                         int(std::lround(w)), int(std::lround(h)));
        };
        auto outline = [&](const QRect &r) {
            p.fillRect(QRect(r.left(), r.top(), r.width(), lw), col);
            p.fillRect(QRect(r.left(), r.bottom() - lw + 1, r.width(), lw), col);
            p.fillRect(QRect(r.left(), r.top(), lw, r.height()), col);
            p.fillRect(QRect(r.right() - lw + 1, r.top(), lw, r.height()), col);
        };
        // Labels sit on the line they describe, as a small tag with a dark background.
        auto label = [&](const QRect &r, const QString &text, bool bottom) {
            if (!labels)
                return;
            const QFontMetrics fm(font);
            const int pad = std::max(2, font.pixelSize() / 4);
            const QRect tb(0, 0, fm.horizontalAdvance(text) + pad * 2, fm.height() + pad);
            const int x = r.left() + int(r.width() * 0.03);
            const int y = (bottom ? r.bottom() - lw / 2 : r.top() + lw / 2) - tb.height() / 2;
            const QRect box = tb.translated(x, y);
            p.fillRect(box, ctx.color(QStringLiteral("#000000"), 0.85));
            p.setPen(col);
            p.drawText(box, Qt::AlignCenter, text);
        };

        if (flag(props, QStringLiteral("showAction"), true)) {
            const double pct = num(props, QStringLiteral("action"), 93);
            const QRect r = rectFor(pct);
            outline(r);
            label(r, QStringLiteral("Action safe %1%").arg(pct), false);
        }
        if (flag(props, QStringLiteral("showGraphics"), true)) {
            const double pct = num(props, QStringLiteral("graphics"), 90);
            const QRect r = rectFor(pct);
            outline(r);
            label(r, QStringLiteral("Graphics safe %1%").arg(pct), true);
        }

        const double frameAr = f.width() / f.height();
        auto marker = [&](double ar, const QString &text) {
            if (std::fabs(ar - frameAr) < 0.005)
                return;
            QPen pen(col, lw, Qt::DashLine);
            p.setPen(pen);
            if (ar < frameAr) {
                const double w = f.height() * ar;
                const int x0 = int(std::lround(f.center().x() - w / 2)), x1 = int(std::lround(f.center().x() + w / 2));
                p.drawLine(x0, int(f.top()), x0, int(f.bottom()));
                p.drawLine(x1, int(f.top()), x1, int(f.bottom()));
                if (labels) {
                    p.setPen(col);
                    p.drawText(QRect(x0 + lw * 2, int(f.center().y()), int(w / 2), font.pixelSize() * 2), Qt::AlignLeft, text);
                }
            } else {
                const double h = f.width() / ar;
                const int y0 = int(std::lround(f.center().y() - h / 2)), y1 = int(std::lround(f.center().y() + h / 2));
                p.drawLine(int(f.left()), y0, int(f.right()), y0);
                p.drawLine(int(f.left()), y1, int(f.right()), y1);
                if (labels) {
                    p.setPen(col);
                    p.drawText(QRect(int(f.center().x() + f.width() * 0.05), y0 + lw * 2, int(f.width() / 3), font.pixelSize() * 2),
                               Qt::AlignLeft, text);
                }
            }
        };
        if (flag(props, QStringLiteral("a43"))) marker(4.0 / 3.0, QStringLiteral("4:3"));
        if (flag(props, QStringLiteral("a149"))) marker(14.0 / 9.0, QStringLiteral("14:9"));
        if (flag(props, QStringLiteral("a185"))) marker(1.85, QStringLiteral("1.85:1"));
        if (flag(props, QStringLiteral("a239"))) marker(2.39, QStringLiteral("2.39:1"));

        if (flag(props, QStringLiteral("centreMark"), true)) {
            const int arm = int(f.height() * 0.025);
            const QPoint c = f.center().toPoint();
            p.fillRect(QRect(c.x() - arm, c.y() - lw / 2, arm * 2, lw), col);
            p.fillRect(QRect(c.x() - lw / 2, c.y() - arm, lw, arm * 2), col);
        }
    }

    QRectF bounds(const LayerInstance &, const QVariantMap &, const PaintContext &ctx) const override { return ctx.frame; }
};

// ---------------------------------------------------------------- Motion bar
class MotionBarLayer : public LayerType
{
public:
    QString id() const override { return QStringLiteral("motionbar"); }
    QString name() const override { return QStringLiteral("Motion bar"); }

    Schema schema() const override
    {
        Schema s;
        s << grouped(enumProp(QStringLiteral("mode"), QStringLiteral("Movement"), QStringLiteral("bounce"),
                              {QStringLiteral("bounce"), QStringLiteral("sweep")},
                              {QStringLiteral("Back and forth"), QStringLiteral("Left to right, repeating")}),
                     QStringLiteral("Motion"));
        PropDef period = numberProp(QStringLiteral("period"), QStringLiteral("Time per pass"), 2, 0.1, 60, 0.1, QStringLiteral("s"));
        period.group = QStringLiteral("Motion");
        s << period;
        s << grouped(numberProp(QStringLiteral("barWidth"), QStringLiteral("Bar width"), 4, 0.2, 50, 0.1, QStringLiteral("% of width")), QStringLiteral("Bar"));
        s << grouped(colorProp(QStringLiteral("colour"), QStringLiteral("Bar colour"), QStringLiteral("brand:accent")), QStringLiteral("Bar"));
        s << grouped(numberProp(QStringLiteral("height"), QStringLiteral("Band height"), 3, 0.2, 100, 0.1, QStringLiteral("% of height")), QStringLiteral("Band"));
        s << grouped(numberProp(QStringLiteral("y"), QStringLiteral("Band position"), 96, 0, 100, 0.5, QStringLiteral("%")), QStringLiteral("Band"));
        s << grouped(colorProp(QStringLiteral("track"), QStringLiteral("Band colour"), QStringLiteral("#000000")), QStringLiteral("Band"));
        s << grouped(numberProp(QStringLiteral("trackOpacity"), QStringLiteral("Band opacity"), 100, 0, 100, 1, QStringLiteral("%")), QStringLiteral("Band"));
        return s;
    }

    QRectF band(const QVariantMap &props, const PaintContext &ctx) const
    {
        const double h = num(props, QStringLiteral("height"), 3) * ctx.frame.height() / 100.0;
        const double cy = ctx.frame.top() + num(props, QStringLiteral("y"), 96) * ctx.frame.height() / 100.0;
        return QRectF(ctx.frame.left(), cy - h / 2, ctx.frame.width(), h);
    }

    void paint(QPainter &p, const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        const QRectF b = band(props, ctx);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.fillRect(b, ctx.color(str(props, QStringLiteral("track")), num(props, QStringLiteral("trackOpacity"), 100) / 100.0));
        const double period = std::max(0.05, num(props, QStringLiteral("period"), 2));
        const double phase = std::fmod(ctx.time / period, 1.0);
        const double bw = num(props, QStringLiteral("barWidth"), 4) * b.width() / 100.0;
        double x;
        if (str(props, QStringLiteral("mode")) == QLatin1String("sweep"))
            x = b.left() - bw + phase * (b.width() + bw);
        else
            x = b.left() + (1.0 - std::fabs(2.0 * std::fmod(ctx.time / period / 2.0, 1.0) - 1.0)) * (b.width() - bw);
        p.save();
        p.setClipRect(b);
        p.fillRect(QRectF(x, b.top(), bw, b.height()), ctx.color(str(props, QStringLiteral("colour"))));
        p.restore();
    }

    QRectF bounds(const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        return band(props, ctx);
    }

    bool animated(const LayerInstance &, const QVariantMap &) const override { return true; }
};

// ---------------------------------------------------------------- Centre motion element
class MotionElementLayer : public LayerType
{
public:
    QString id() const override { return QStringLiteral("motion"); }
    QString name() const override { return QStringLiteral("Centre motion element"); }
    bool acceptsChildren() const override { return true; }

    Schema schema() const override
    {
        Schema s;
        const QString shapeG = QStringLiteral("Shape");
        s << grouped(enumProp(QStringLiteral("shape"), QStringLiteral("Shape"), QStringLiteral("star"),
                              {QStringLiteral("star"), QStringLiteral("circle"), QStringLiteral("ring"), QStringLiteral("square"),
                               QStringLiteral("polygon"), QStringLiteral("custom")},
                              {QStringLiteral("Star"), QStringLiteral("Circle"), QStringLiteral("Ring"), QStringLiteral("Square"),
                               QStringLiteral("Polygon"), QStringLiteral("Custom image / SVG")}),
                     shapeG);
        PropDef pts = grouped(intProp(QStringLiteral("points"), QStringLiteral("Points / sides"), 5, 3, 24), shapeG);
        pts.visibleIf = QStringLiteral("shape=star|polygon");
        s << pts;
        PropDef inner = grouped(numberProp(QStringLiteral("inner"), QStringLiteral("Star inner radius"), 45, 5, 95, 1, QStringLiteral("%")), shapeG);
        inner.visibleIf = QStringLiteral("shape=star");
        s << inner;
        PropDef img = grouped(imageProp(QStringLiteral("image"), QStringLiteral("Shape image"), QStringLiteral("brand:logo")), shapeG);
        img.visibleIf = QStringLiteral("shape=custom");
        s << img;
        s << grouped(numberProp(QStringLiteral("size"), QStringLiteral("Size"), 24, 1, 150, 0.5, QStringLiteral("% of height")), shapeG);
        PropDef fill = grouped(colorProp(QStringLiteral("fill"), QStringLiteral("Fill"), QStringLiteral("brand:accent")), shapeG);
        fill.visibleIf = QStringLiteral("shape=star|circle|ring|square|polygon");
        s << fill;
        PropDef fo = grouped(numberProp(QStringLiteral("fillOpacity"), QStringLiteral("Fill opacity"), 100, 0, 100, 1, QStringLiteral("%")), shapeG);
        fo.visibleIf = fill.visibleIf;
        s << fo;
        PropDef oc = grouped(colorProp(QStringLiteral("outline"), QStringLiteral("Outline"), QStringLiteral("brand:text")), shapeG);
        oc.visibleIf = fill.visibleIf;
        s << oc;
        PropDef ow = grouped(numberProp(QStringLiteral("outlineWidth"), QStringLiteral("Outline width"), 1.5, 0, 20, 0.1, QStringLiteral("% of size")), shapeG);
        ow.visibleIf = fill.visibleIf;
        s << ow;

        const QString motionG = QStringLiteral("Motion");
        PropDef rot = grouped(numberProp(QStringLiteral("rotate"), QStringLiteral("Rotation speed"), 36, -720, 720, 1, QStringLiteral("°/s")), motionG);
        rot.help = QStringLiteral("0 = no rotation. Negative values spin anticlockwise.");
        s << rot;
        s << grouped(numberProp(QStringLiteral("pulse"), QStringLiteral("Pulse amount"), 0, 0, 100, 1, QStringLiteral("%")), motionG);
        PropDef pr = grouped(numberProp(QStringLiteral("pulseRate"), QStringLiteral("Pulse rate"), 0.5, 0.05, 10, 0.05, QStringLiteral("Hz")), motionG);
        s << pr;
        s << grouped(numberProp(QStringLiteral("orbit"), QStringLiteral("Orbit radius"), 0, 0, 50, 0.5, QStringLiteral("% of height")), motionG);
        s << grouped(numberProp(QStringLiteral("orbitRate"), QStringLiteral("Orbit speed"), 0.1, -5, 5, 0.01, QStringLiteral("rev/s")), motionG);

        const QString contentG = QStringLiteral("Content inside the shape");
        s << grouped(boolProp(QStringLiteral("contentRotates"), QStringLiteral("Content rotates with shape"), false), contentG);
        s << grouped(boolProp(QStringLiteral("contentPulses"), QStringLiteral("Content pulses with shape"), true), contentG);
        s << grouped(boolProp(QStringLiteral("clip"), QStringLiteral("Clip content to shape"), false), contentG, Operator);

        s << pos(QStringLiteral("x"), QStringLiteral("X"), 50) << pos(QStringLiteral("y"), QStringLiteral("Y"), 50);
        return s;
    }

    static QPainterPath shapePath(const QString &shape, double R, int n, double inner)
    {
        QPainterPath path;
        if (shape == QLatin1String("circle") || shape == QLatin1String("custom")) {
            path.addEllipse(QPointF(0, 0), R, R);
        } else if (shape == QLatin1String("ring")) {
            path.setFillRule(Qt::OddEvenFill);
            path.addEllipse(QPointF(0, 0), R, R);
            path.addEllipse(QPointF(0, 0), R * 0.72, R * 0.72);
        } else if (shape == QLatin1String("square")) {
            const double h = R * 0.78;
            path.addRect(QRectF(-h, -h, 2 * h, 2 * h));
        } else {
            const bool star = shape == QLatin1String("star");
            const int count = star ? n * 2 : n;
            for (int i = 0; i < count; ++i) {
                const double a = -kPi / 2 + i * 2 * kPi / count;
                const double r = (star && (i % 2)) ? R * inner : R;
                const QPointF pt(r * std::cos(a), r * std::sin(a));
                if (i == 0) path.moveTo(pt);
                else path.lineTo(pt);
            }
            path.closeSubpath();
        }
        return path;
    }

    struct State { QPointF centre; double radius; double angle; double scale; };

    State state(const QVariantMap &props, const PaintContext &ctx) const
    {
        State s;
        const double t = ctx.time;
        s.centre = ctx.point(num(props, QStringLiteral("x"), 50), num(props, QStringLiteral("y"), 50));
        s.radius = num(props, QStringLiteral("size"), 24) * ctx.unit() / 2.0;
        const double orbit = num(props, QStringLiteral("orbit"), 0) * ctx.unit();
        if (orbit > 0) {
            const double a = 2 * kPi * num(props, QStringLiteral("orbitRate"), 0.1) * t - kPi / 2;
            s.centre += QPointF(orbit * std::cos(a), orbit * std::sin(a));
        }
        s.angle = std::fmod(num(props, QStringLiteral("rotate"), 36) * t, 360.0);
        s.scale = 1.0 + num(props, QStringLiteral("pulse"), 0) / 100.0 *
                            std::sin(2 * kPi * num(props, QStringLiteral("pulseRate"), 0.5) * t);
        return s;
    }

    void paint(QPainter &p, const LayerInstance &layer, const QVariantMap &props, const PaintContext &ctx) const override
    {
        const State st = state(props, ctx);
        const QString shape = str(props, QStringLiteral("shape"), QStringLiteral("star"));
        const double R = st.radius;
        const QPainterPath path = shapePath(shape, R, std::max(3, integer(props, QStringLiteral("points"), 5)),
                                            num(props, QStringLiteral("inner"), 45) / 100.0);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.save();
        p.translate(st.centre);

        QTransform shapeT;
        shapeT.rotate(st.angle);
        shapeT.scale(st.scale, st.scale);

        p.save();
        p.setTransform(shapeT, true);
        if (shape == QLatin1String("custom")) {
            const QString src = ctx.resolveImage(str(props, QStringLiteral("image")));
            const double aspect = ctx.images ? ctx.images->aspect(src) : 1.0;
            const double hh = aspect >= 1.0 ? 2 * R / aspect : 2 * R; // fit inside the shape's circle
            const QRectF r(-hh * aspect / 2, -hh / 2, hh * aspect, hh);
            const double scale = std::sqrt(std::fabs(p.worldTransform().determinant()));
            const QImage img = ctx.images ? ctx.images->get(src, int(std::ceil(hh * std::max(1.0, scale))), ctx.fmt) : QImage();
            if (img.isNull())
                drawPlaceholder(p, r, ctx, QStringLiteral("Shape image"));
            else
                p.drawImage(r, img);
        } else {
            const double ow = num(props, QStringLiteral("outlineWidth"), 1.5) / 100.0 * 2 * R;
            p.setBrush(ctx.color(str(props, QStringLiteral("fill")), num(props, QStringLiteral("fillOpacity"), 100) / 100.0));
            if (ow > 0) {
                QPen pen(ctx.color(str(props, QStringLiteral("outline"))), ow);
                pen.setJoinStyle(Qt::MiterJoin);
                pen.setMiterLimit(8);
                p.setPen(pen);
            } else {
                p.setPen(Qt::NoPen);
            }
            p.drawPath(path);
        }
        p.restore();

        if (!layer.children.isEmpty()) {
            QTransform contentT;
            if (flag(props, QStringLiteral("contentRotates")))
                contentT.rotate(st.angle);
            if (flag(props, QStringLiteral("contentPulses"), true))
                contentT.scale(st.scale, st.scale);
            p.save();
            p.setTransform(contentT, true);
            if (flag(props, QStringLiteral("clip"))) {
                bool ok = true;
                const QTransform toContent = shapeT * contentT.inverted(&ok);
                if (ok)
                    p.setClipPath(toContent.map(path), Qt::IntersectClip);
            }
            PaintContext child = ctx;
            child.frame = QRectF(-R, -R, 2 * R, 2 * R);
            for (const LayerInstance &c : layer.children)
                paintLayer(p, c, child);
            p.restore();
        }
        p.restore();
    }

    QRectF bounds(const LayerInstance &, const QVariantMap &props, const PaintContext &ctx) const override
    {
        const QPointF c = ctx.point(num(props, QStringLiteral("x"), 50), num(props, QStringLiteral("y"), 50));
        const double r = num(props, QStringLiteral("size"), 24) * ctx.unit() / 2.0 * (1.0 + num(props, QStringLiteral("pulse"), 0) / 100.0) +
                         num(props, QStringLiteral("orbit"), 0) * ctx.unit();
        return QRectF(c.x() - r, c.y() - r, 2 * r, 2 * r);
    }

    bool animated(const LayerInstance &layer, const QVariantMap &props) const override
    {
        if (num(props, QStringLiteral("rotate"), 36) != 0.0 || num(props, QStringLiteral("pulse"), 0) > 0.0 ||
            (num(props, QStringLiteral("orbit"), 0) > 0.0 && num(props, QStringLiteral("orbitRate"), 0.1) != 0.0))
            return true;
        return LayerType::animated(layer, props);
    }
};

} // namespace

void registerLayerTypes(QVector<const LayerType *> &list)
{
    static MotionElementLayer motion;
    static TextLayer text;
    static ImageLayer image;
    static BoxLayer box;
    static CircleLayer circle;
    static SafeAreaLayer safe;
    static MotionBarLayer bar;
    list << &motion << &text << &image << &box << &circle << &safe << &bar;
}

} // namespace bars
