#include "renderer.h"

#include "pattern.h"

#include <algorithm>
#include <cmath>
#include <QJsonDocument>
#include <QPainter>

namespace bars {

static QString patternKey(const CardTemplate &tpl, const RenderTarget &t)
{
    return QStringLiteral("%1|%2x%3|%4|%5|%6|%7")
        .arg(tpl.patternId)
        .arg(t.size.width())
        .arg(t.size.height())
        .arg(t.fmt.bits)
        .arg(rangeId(t.fmt.range), colorimetryId(t.fmt.colorimetry),
             QString::fromUtf8(QJsonDocument(QJsonObject::fromVariantMap(tpl.patternProps)).toJson(QJsonDocument::Compact)));
}

const QImage &Renderer::patternImage(const CardTemplate &tpl, const RenderTarget &target)
{
    const QString key = patternKey(tpl, target);
    if (key != m_patternKey || m_pattern.isNull()) {
        Canvas canvas(target.size, target.fmt);
        tpl.pattern()->render(canvas, tpl.resolvedPatternProps());
        m_pattern = canvas.image();
        m_patternKey = key;
    }
    return m_pattern;
}

bool Renderer::isAnimated(const CardTemplate &tpl)
{
    for (const LayerInstance &l : tpl.layers)
        if (layerTreeAnimated(l))
            return true;
    return false;
}

PaintContext Renderer::paintContext(const CardTemplate &tpl, const RenderTarget &target, double timeSec, const QDateTime &now)
{
    PaintContext ctx;
    ctx.canvasSize = target.size;
    ctx.fmt = target.fmt;
    ctx.brand = &tpl.brand;
    ctx.images = &m_images;
    ctx.time = timeSec;
    ctx.frame = QRectF(QPointF(0, 0), QSizeF(target.size));
    ctx.editorHints = target.editorHints;
    ctx.tokens.tpl = &tpl;
    ctx.tokens.outputName = target.outputName;
    ctx.tokens.size = target.tokenSize.isValid() ? target.tokenSize : target.size;
    ctx.tokens.fmt = target.fmt;
    ctx.tokens.now = now;
    return ctx;
}

QImage Renderer::render(const CardTemplate &tpl, const RenderTarget &target, double timeSec, const QDateTime &now,
                        quint64 revision)
{
    if (target.size.isEmpty())
        return {};
    const bool animated = isAnimated(tpl);
    QString fullKey;
    if (revision != 0 && !animated) {
        fullKey = QStringLiteral("%1|%2x%3|%4|%5|%6|%7|%8")
                      .arg(revision)
                      .arg(target.size.width())
                      .arg(target.size.height())
                      .arg(target.fmt.bits)
                      .arg(rangeId(target.fmt.range), colorimetryId(target.fmt.colorimetry), target.outputName)
                      .arg(int(target.editorHints));
        // Date tokens change once a day; include the date so static cards refresh at midnight.
        fullKey += now.date().toString(Qt::ISODate);
        if (fullKey == m_fullKey && !m_full.isNull())
            return m_full;
    }

    QImage img = patternImage(tpl, target).copy();
    if (!tpl.layers.isEmpty()) {
        QPainter p(&img);
        const PaintContext ctx = paintContext(tpl, target, timeSec, now);
        for (const LayerInstance &l : tpl.layers)
            paintLayer(p, l, ctx);
    }
    if (!fullKey.isEmpty()) {
        m_fullKey = fullKey;
        m_full = img;
    }
    return img;
}

void Renderer::clearCaches()
{
    m_images.clear();
    m_patternKey.clear();
    m_pattern = QImage();
    m_fullKey.clear();
    m_full = QImage();
}

} // namespace bars
