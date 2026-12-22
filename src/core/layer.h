#pragma once

#include "brandkit.h"
#include "properties.h"
#include "signalformat.h"
#include "tokens.h"

#include <QFont>
#include <QJsonObject>
#include <QPainter>
#include <QRectF>
#include <QVector>

namespace bars {

class ImageCache;

// One layer placed on a card: its type, settings and (for container layers such as the
// centre motion element) child layers.
struct LayerInstance {
    QString uid;
    QString type;
    QString name;
    bool visible = true;
    QVariantMap props;
    QVector<LayerInstance> children;

    QJsonObject toJson() const;
    static LayerInstance fromJson(const QJsonObject &o);
    static LayerInstance create(const QString &type, const QString &name = QString(), const QVariantMap &props = {});
    static QString newUid();
};

// Everything a layer needs to draw itself.
struct PaintContext {
    QSize canvasSize;
    SignalFormat fmt;
    const BrandKit *brand = nullptr;
    ImageCache *images = nullptr;
    TokenContext tokens;
    double time = 0.0;    // seconds, drives animation
    QRectF frame;         // normalised positions/sizes are relative to this rectangle
    bool editorHints = false; // draw placeholders for missing images (never in exports or live)

    // Resolve "#rrggbb" / "brand:<slot>" to a display colour, then to the output's code space.
    QColor sourceColor(const QString &spec) const;
    QColor color(const QString &spec, double alpha = 1.0) const;
    QString resolveImage(const QString &spec) const;
    QFont font(const QString &spec, double pixelSize, bool bold) const;
    QPointF point(double xPercent, double yPercent) const; // percent of frame
    double unit() const { return frame.height() / 100.0; } // 1% of frame height
};

class LayerType
{
public:
    virtual ~LayerType() = default;
    virtual QString id() const = 0;
    virtual QString name() const = 0;
    virtual QString icon() const { return QString(); }
    virtual QString explainKey() const { return QStringLiteral("layer.") + id(); }
    virtual Schema schema() const = 0;   // type-specific properties
    Schema fullSchema() const;           // common + type-specific

    virtual void paint(QPainter &p, const LayerInstance &layer, const QVariantMap &props, const PaintContext &ctx) const = 0;
    // Area the layer can cover (over its whole animation), in canvas pixels.
    virtual QRectF bounds(const LayerInstance &layer, const QVariantMap &props, const PaintContext &ctx) const = 0;
    virtual bool animated(const LayerInstance &layer, const QVariantMap &props) const;
    virtual bool acceptsChildren() const { return false; }
    virtual bool canBeChild() const { return false; }
    // Whether covering measurement regions should raise a warning (line overlays do not).
    virtual bool checksOverlap() const { return true; }
};

class LayerRegistry
{
public:
    static const QVector<const LayerType *> &all();
    static const LayerType *find(const QString &id);
};

void registerLayerTypes(QVector<const LayerType *> &list);

// Paint a layer (and its children) with opacity, if visible.
void paintLayer(QPainter &p, const LayerInstance &layer, const PaintContext &ctx);
bool layerTreeAnimated(const LayerInstance &layer);

} // namespace bars
