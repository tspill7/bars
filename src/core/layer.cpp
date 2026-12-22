#include "layer.h"

#include "imagecache.h"

#include <algorithm>
#include <cmath>
#include <QFontDatabase>
#include <QJsonArray>
#include <QUuid>

namespace bars {

QJsonObject LayerInstance::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("uid")] = uid;
    o[QStringLiteral("type")] = type;
    o[QStringLiteral("name")] = name;
    o[QStringLiteral("visible")] = visible;
    o[QStringLiteral("props")] = QJsonObject::fromVariantMap(props);
    if (!children.isEmpty()) {
        QJsonArray a;
        for (const LayerInstance &c : children)
            a.append(c.toJson());
        o[QStringLiteral("children")] = a;
    }
    return o;
}

LayerInstance LayerInstance::fromJson(const QJsonObject &o)
{
    LayerInstance l;
    l.uid = o.value(QStringLiteral("uid")).toString();
    if (l.uid.isEmpty())
        l.uid = newUid();
    l.type = o.value(QStringLiteral("type")).toString();
    l.name = o.value(QStringLiteral("name")).toString();
    l.visible = o.value(QStringLiteral("visible")).toBool(true);
    l.props = o.value(QStringLiteral("props")).toObject().toVariantMap();
    for (const QJsonValue &v : o.value(QStringLiteral("children")).toArray())
        l.children.push_back(fromJson(v.toObject()));
    return l;
}

QString LayerInstance::newUid() { return QUuid::createUuid().toString(QUuid::Id128).left(12); }

LayerInstance LayerInstance::create(const QString &type, const QString &name, const QVariantMap &props)
{
    LayerInstance l;
    l.uid = newUid();
    l.type = type;
    const LayerType *t = LayerRegistry::find(type);
    l.name = name.isEmpty() && t ? t->name() : name;
    l.props = props;
    return l;
}

// ---------------------------------------------------------------- PaintContext
QColor PaintContext::sourceColor(const QString &spec) const
{
    if (spec.startsWith(QLatin1String("brand:")) && brand)
        return brand->color(spec.mid(6));
    const QColor c(spec);
    return c.isValid() ? c : QColor(Qt::white);
}

QColor PaintContext::color(const QString &spec, double alpha) const
{
    const QColor s = sourceColor(spec);
    // Display colours are treated as levels: 255 = 100%, 0 = 0%.
    return fmt.codeColor(Level{s.redF(), s.greenF(), s.blueF()}, alpha * s.alphaF());
}

QString PaintContext::resolveImage(const QString &spec) const
{
    if (spec == QLatin1String("brand:logo"))
        return brand ? brand->logo : QString();
    if (spec == QLatin1String("brand:logoAlt"))
        return brand ? brand->logoAlt : QString();
    return spec;
}

QFont PaintContext::font(const QString &spec, double pixelSize, bool bold) const
{
    QFont f;
    QString family = (spec.isEmpty() || spec == QLatin1String("brand")) ? (brand ? brand->fontFamily() : QString()) : spec;
    if (!family.isEmpty())
        f.setFamily(family);
    f.setPixelSize(std::max(1, int(std::lround(pixelSize))));
    f.setBold(bold);
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}

QPointF PaintContext::point(double xPercent, double yPercent) const
{
    return QPointF(frame.left() + frame.width() * xPercent / 100.0, frame.top() + frame.height() * yPercent / 100.0);
}

// ---------------------------------------------------------------- LayerType
Schema LayerType::fullSchema() const
{
    Schema s = schema();
    PropDef op = numberProp(QStringLiteral("opacity"), QStringLiteral("Opacity"), 100, 0, 100, 1, QStringLiteral("%"));
    op.group = QStringLiteral("Layer");
    s << op;
    if (checksOverlap()) {
        PropDef ov = boolProp(QStringLiteral("allowOverlap"), QStringLiteral("Allow over measurement areas"), false);
        ov.group = QStringLiteral("Layer");
        ov.level = Operator;
        ov.help = QStringLiteral("Silences the warning when this layer covers bars, PLUGE or other measurement areas.");
        s << ov;
    }
    return s;
}

bool LayerType::animated(const LayerInstance &layer, const QVariantMap &) const
{
    for (const LayerInstance &c : layer.children)
        if (layerTreeAnimated(c))
            return true;
    return false;
}

const QVector<const LayerType *> &LayerRegistry::all()
{
    static const QVector<const LayerType *> list = [] {
        QVector<const LayerType *> l;
        registerLayerTypes(l);
        return l;
    }();
    return list;
}

const LayerType *LayerRegistry::find(const QString &id)
{
    for (const LayerType *t : all())
        if (t->id() == id)
            return t;
    return nullptr;
}

void paintLayer(QPainter &p, const LayerInstance &layer, const PaintContext &ctx)
{
    if (!layer.visible)
        return;
    const LayerType *t = LayerRegistry::find(layer.type);
    if (!t)
        return;
    const QVariantMap props = withDefaults(t->fullSchema(), layer.props);
    const double opacity = std::clamp(num(props, QStringLiteral("opacity"), 100) / 100.0, 0.0, 1.0);
    if (opacity <= 0.0)
        return;
    p.save();
    p.setOpacity(p.opacity() * opacity);
    t->paint(p, layer, props, ctx);
    p.restore();
}

bool layerTreeAnimated(const LayerInstance &layer)
{
    if (!layer.visible)
        return false;
    const LayerType *t = LayerRegistry::find(layer.type);
    return t && t->animated(layer, withDefaults(t->fullSchema(), layer.props));
}

} // namespace bars
