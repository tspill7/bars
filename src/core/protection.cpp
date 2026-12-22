#include "protection.h"

#include "imagecache.h"
#include "pattern.h"

#include <algorithm>
#include <cmath>
#include <QSet>

namespace bars {

QVector<ProtectionWarning> checkProtection(const CardTemplate &tpl, QSize size, ImageCache *images)
{
    QVector<ProtectionWarning> out;
    const QVector<Region> regions = tpl.pattern()->regions(size, tpl.resolvedPatternProps());
    PaintContext ctx;
    ctx.canvasSize = size;
    ctx.fmt = tpl.signal;
    ctx.brand = &tpl.brand;
    ctx.images = images;
    ctx.frame = QRectF(QPointF(0, 0), QSizeF(size));
    ctx.tokens.tpl = &tpl;
    ctx.tokens.size = size;
    ctx.tokens.fmt = tpl.signal;
    ctx.tokens.now = QDateTime::currentDateTime();
    ctx.tokens.outputName = QStringLiteral("Output 1");

    for (const LayerInstance &l : tpl.layers) {
        if (!l.visible)
            continue;
        const LayerType *t = LayerRegistry::find(l.type);
        if (!t || !t->checksOverlap())
            continue;
        const QVariantMap props = withDefaults(t->fullSchema(), l.props);
        if (flag(props, QStringLiteral("allowOverlap")) || num(props, QStringLiteral("opacity"), 100) <= 0)
            continue;
        const QRect b = t->bounds(l, props, ctx).toAlignedRect();
        QStringList areas;
        QSet<QString> seen;
        for (const Region &r : regions) {
            if (!r.measurement)
                continue;
            const QRect hit = r.rect.intersected(b);
            // Ignore slivers of a couple of pixels from anti-aliasing / rounding.
            if (hit.width() < 3 || hit.height() < 3)
                continue;
            QString label = r.label;
            // Group the ramp/PLUGE/bars sub-areas under friendlier names.
            if (r.key.endsWith(QLatin1String(".pluge"))) label = QStringLiteral("PLUGE");
            else if (r.key == QLatin1String("rp219.bars")) label = QStringLiteral("colour bars");
            if (!seen.contains(label)) {
                seen.insert(label);
                areas << label;
            }
        }
        if (areas.isEmpty())
            continue;
        ProtectionWarning w;
        w.layerUid = l.uid;
        w.layerName = l.name.isEmpty() ? t->name() : l.name;
        w.areas = areas;
        QStringList shown = areas.mid(0, 3);
        QString list = shown.join(QStringLiteral(", "));
        if (areas.size() > 3)
            list += QStringLiteral(" and %1 more").arg(areas.size() - 3);
        w.message = QStringLiteral("“%1” covers %2. Measurements there won't be reliable.").arg(w.layerName, list);
        out.push_back(w);
    }
    return out;
}

} // namespace bars
