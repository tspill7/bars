#include "previewwidget.h"

#include "canvas.h"
#include "pattern.h"

#include <algorithm>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <cmath>

using namespace bars;

PreviewWidget::PreviewWidget(QWidget *parent)
    : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumSize(320, 180);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setFocusPolicy(Qt::ClickFocus);
    m_clock.start();
    m_timer.setInterval(16);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        renderDisplay();
        update();
    });
}

void PreviewWidget::setCard(const CardTemplate *card, quint64 revision)
{
    m_card = card;
    m_revision = revision;
    m_regionsSize = QSize();
    renderDisplay();
    updateTimer();
    update();
}

void PreviewWidget::setSelectedLayer(const QString &uid)
{
    m_selected = uid;
    update();
}

void PreviewWidget::setExplainMode(bool on)
{
    m_explain = on;
    setCursor(on ? Qt::WhatsThisCursor : Qt::ArrowCursor);
    m_hoverRegion = -1;
    m_hoverLayer.clear();
    update();
}

void PreviewWidget::setPlaying(bool on)
{
    if (on == m_playing)
        return;
    if (!on)
        m_frozenTime = animationTime(); // hold the current frame
    else
        m_clock.restart();              // resume from the held frame
    m_playing = on;
    updateTimer();
    renderDisplay();
    update();
}

double PreviewWidget::animationTime() const
{
    return m_playing ? m_frozenTime + m_clock.elapsed() / 1000.0 : m_frozenTime;
}

void PreviewWidget::setExpandNarrow(bool on)
{
    m_expand = on;
    renderDisplay();
    update();
}

void PreviewWidget::setZoomFit(bool fit)
{
    m_fit = fit;
    m_pan = QPointF();
    renderDisplay();
    update();
}

void PreviewWidget::setWarnings(const QVector<ProtectionWarning> &w)
{
    m_warnings = w;
    update();
}

void PreviewWidget::updateTimer()
{
    const bool anim = m_card && m_playing && Renderer::isAnimated(*m_card);
    if (anim && !m_timer.isActive())
        m_timer.start();
    else if (!anim && m_timer.isActive())
        m_timer.stop();
}

QSize PreviewWidget::cardSize() const { return m_card ? m_card->format.size() : QSize(1920, 1080); }

QRectF PreviewWidget::imageRect() const
{
    const QSizeF cs = cardSize();
    const QRectF area = QRectF(rect()).adjusted(12, 12, -12, -12);
    if (m_fit) {
        const double s = std::min(area.width() / cs.width(), area.height() / cs.height());
        const QSizeF sz = cs * s;
        return QRectF(area.center() - QPointF(sz.width() / 2, sz.height() / 2), sz);
    }
    const double dpr = devicePixelRatioF();
    const QSizeF sz = cs / dpr; // 1 card pixel = 1 physical pixel
    QPointF tl = QPointF(rect().center()) - QPointF(sz.width() / 2, sz.height() / 2) + m_pan;
    tl = QPointF(std::round(tl.x() * dpr) / dpr, std::round(tl.y() * dpr) / dpr);
    return QRectF(tl, sz);
}

QPointF PreviewWidget::toCard(const QPointF &w) const
{
    const QRectF r = imageRect();
    const QSizeF cs = cardSize();
    return QPointF((w.x() - r.left()) / r.width() * cs.width(), (w.y() - r.top()) / r.height() * cs.height());
}

QRectF PreviewWidget::toWidget(const QRectF &c) const
{
    const QRectF r = imageRect();
    const QSizeF cs = cardSize();
    const double sx = r.width() / cs.width(), sy = r.height() / cs.height();
    return QRectF(r.left() + c.left() * sx, r.top() + c.top() * sy, c.width() * sx, c.height() * sy);
}

void PreviewWidget::renderDisplay()
{
    if (!m_card)
        return;
    QSize target = cardSize();
    if (m_fit) {
        // Render no larger than the on-screen size; patterns are resolution independent.
        const QSizeF phys = imageRect().size() * devicePixelRatioF();
        if (phys.width() < target.width())
            target = QSize(std::max(16, int(std::lround(phys.width()))), std::max(16, int(std::lround(phys.height()))));
    }
    RenderTarget t{target, m_card->signal, QStringLiteral("Output 1"), true, cardSize()};
    const QImage img = m_renderer.render(*m_card, t, animationTime(), QDateTime::currentDateTime(), m_revision);
    m_display = toDisplayImage(img, m_card->signal, m_expand);
    m_display.setDevicePixelRatio(1.0);
}

const QImage &PreviewWidget::fullResImage()
{
    if (m_card && (m_full.isNull() || m_fullRevision != m_revision || m_full.size() != cardSize())) {
        RenderTarget t{cardSize(), m_card->signal, QStringLiteral("Output 1"), false};
        m_full = m_fullRenderer.render(*m_card, t, animationTime());
        m_fullRevision = m_revision;
    }
    return m_full;
}

void PreviewWidget::resizeEvent(QResizeEvent *)
{
    renderDisplay();
}

void PreviewWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), QColor(0x0f, 0x11, 0x14));
    if (!m_card)
        return;
    const QRectF r = imageRect();
    const bool exact = std::fabs(r.width() * devicePixelRatioF() - m_display.width()) < 0.5;
    p.setRenderHint(QPainter::SmoothPixmapTransform, !exact);
    p.drawImage(r, m_display);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.setPen(QPen(QColor(0x33, 0x39, 0x42), 1));
    p.drawRect(r.adjusted(-0.5, -0.5, 0.5, 0.5));

    p.setRenderHint(QPainter::Antialiasing, true);
    // Protection warnings
    for (const ProtectionWarning &w : m_warnings) {
        const QRectF b = toWidget(layerBounds(w.layerUid));
        if (b.isEmpty())
            continue;
        p.setPen(QPen(QColor(0xff, 0x6b, 0x4a), 1.5, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(b);
    }
    // Selection
    if (!m_selected.isEmpty() && !m_explain) {
        const QRectF b = toWidget(layerBounds(m_selected));
        if (!b.isEmpty()) {
            p.setPen(QPen(QColor(0xff, 0xb0, 0x00), 1.5, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(b.adjusted(-2, -2, 2, 2));
        }
    }
    // Explain hover
    if (m_explain && (m_hoverRegion >= 0 || !m_hoverLayer.isEmpty())) {
        QRectF b;
        if (!m_hoverLayer.isEmpty())
            b = toWidget(layerBounds(m_hoverLayer));
        else if (m_hoverRegion < m_regions.size())
            b = toWidget(QRectF(m_regions[m_hoverRegion].rect));
        b = b.intersected(r);
        p.setPen(QPen(QColor(0xff, 0xb0, 0x00), 2));
        p.setBrush(QColor(255, 176, 0, 30));
        p.drawRect(b);
        // Label chip
        QFont f = font();
        f.setBold(true);
        p.setFont(f);
        const QString text = m_hoverLabel + QStringLiteral("  ·  click to explain");
        const QRectF tb = p.fontMetrics().boundingRect(text).adjusted(-8, -4, 8, 4);
        QPointF at(b.center().x() - tb.width() / 2, b.top() - tb.height() - 4);
        if (at.y() < r.top() + 2)
            at.setY(b.top() + 4);
        at.setX(std::clamp(at.x(), r.left() + 2, r.right() - tb.width() - 2));
        const QRectF chip(at, tb.size());
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0x15, 0x18, 0x1d, 235));
        p.drawRoundedRect(chip, 4, 4);
        p.setPen(QColor(0xff, 0xd2, 0x7a));
        p.drawText(chip, Qt::AlignCenter, text);
    }
    // Zoom label
    p.setPen(QColor(0x7d, 0x86, 0x92));
    QFont small = font();
    small.setPointSizeF(std::max(7.0, small.pointSizeF() - 1));
    p.setFont(small);
    const QString zoom = m_fit ? QStringLiteral("Fit · %1%").arg(int(std::lround(r.width() / cardSize().width() * 100 * devicePixelRatioF())))
                               : QStringLiteral("1:1 pixels (right-drag to pan)");
    p.drawText(QRectF(rect()).adjusted(14, 0, -14, -2), Qt::AlignBottom | Qt::AlignRight, zoom);
}

QRectF PreviewWidget::layerBounds(const QString &uid) const
{
    if (!m_card || uid.isEmpty())
        return {};
    for (const LayerInstance &l : m_card->layers) {
        if (l.uid != uid)
            continue;
        const LayerType *t = LayerRegistry::find(l.type);
        if (!t)
            return {};
        RenderTarget target{cardSize(), m_card->signal, QStringLiteral("Output 1"), true};
        auto *self = const_cast<PreviewWidget *>(this);
        const PaintContext ctx = self->m_fullRenderer.paintContext(*m_card, target, animationTime(), QDateTime::currentDateTime());
        return t->bounds(l, withDefaults(t->fullSchema(), l.props), ctx);
    }
    // Child layer: highlight its parent.
    for (const LayerInstance &l : m_card->layers)
        for (const LayerInstance &c : l.children)
            if (c.uid == uid)
                return layerBounds(l.uid);
    return {};
}

QString PreviewWidget::layerAt(const QPointF &cardPt, bool forExplain, QString *type) const
{
    if (!m_card)
        return {};
    for (int i = int(m_card->layers.size()) - 1; i >= 0; --i) {
        const LayerInstance &l = m_card->layers[i];
        if (!l.visible)
            continue;
        const LayerType *t = LayerRegistry::find(l.type);
        if (!t)
            continue;
        // Full-frame line overlays would swallow every click; skip them for hit-testing.
        if (l.type == QLatin1String("safearea"))
            continue;
        if (!forExplain && l.type == QLatin1String("circle"))
            continue;
        if (layerBounds(l.uid).contains(cardPt)) {
            if (type)
                *type = l.type;
            return l.uid;
        }
    }
    return {};
}

void PreviewWidget::updateHover(const QPointF &wp)
{
    if (!m_card)
        return;
    const QPointF c = toCard(wp);
    const QSize cs = cardSize();
    const int x = int(std::floor(c.x())), y = int(std::floor(c.y()));
    if (x < 0 || y < 0 || x >= cs.width() || y >= cs.height()) {
        emit hoverInfo(QString());
        if (m_hoverRegion != -1 || !m_hoverLayer.isEmpty()) {
            m_hoverRegion = -1;
            m_hoverLayer.clear();
            update();
        }
        return;
    }
    if (m_regionsSize != cs) {
        m_regions = m_card->pattern()->regions(cs, m_card->resolvedPatternProps());
        m_regionsSize = cs;
    }
    int region = -1;
    for (int i = 0; i < m_regions.size(); ++i)
        if (m_regions[i].rect.contains(x, y)) {
            region = i;
            break;
        }

    // Code-value inspector
    const QImage &full = fullResImage();
    int r, g, b;
    readCodes(full, m_card->signal, x, y, r, g, b);
    const YCbCr ycc = codesToYCbCr(r, g, b, m_card->signal);
    const SignalFormat &f = m_card->signal;
    auto pct = [&](int code) { return QString::number(f.decode(code) * 100.0, 'f', 1); };
    QString info = QStringLiteral("x %1  y %2   R'G'B' %3 %4 %5   Y'CbCr %6 %7 %8   (%9% %10% %11%)")
                       .arg(x, 4).arg(y, 4)
                       .arg(r, 4).arg(g, 4).arg(b, 4)
                       .arg(ycc.y, 4).arg(ycc.cb, 4).arg(ycc.cr, 4)
                       .arg(pct(r), pct(g), pct(b));
    if (region >= 0)
        info += QStringLiteral("   ·  ") + m_regions[region].label;
    emit hoverInfo(info);

    if (m_explain) {
        QString type;
        const QString layer = layerAt(c, true, &type);
        QString label;
        if (!layer.isEmpty()) {
            const LayerInstance *li = m_card->findLayer(layer);
            label = li ? li->name : type;
        } else if (region >= 0) {
            label = m_regions[region].label;
        }
        if (layer != m_hoverLayer || region != m_hoverRegion || label != m_hoverLabel) {
            m_hoverLayer = layer;
            m_hoverRegion = layer.isEmpty() ? region : -1;
            m_hoverLabel = label;
            update();
        }
    } else {
        setCursor(layerAt(c, false).isEmpty() ? Qt::ArrowCursor : Qt::OpenHandCursor);
    }
}

void PreviewWidget::mousePressEvent(QMouseEvent *e)
{
    if (!m_card)
        return;
    m_pressWidget = e->pos();
    if (e->button() == Qt::RightButton || e->button() == Qt::MiddleButton) {
        if (!m_fit) {
            m_panning = true;
            m_panStart = m_pan;
            setCursor(Qt::ClosedHandCursor);
        }
        return;
    }
    if (e->button() != Qt::LeftButton)
        return;
    const QPointF c = toCard(e->position());
    if (m_explain) {
        QString type;
        const QString layer = layerAt(c, true, &type);
        if (!layer.isEmpty()) {
            const LayerInstance *li = m_card->findLayer(layer);
            emit regionClicked(QStringLiteral("layer.") + type, li ? li->name : type);
            return;
        }
        if (m_hoverRegion >= 0 && m_hoverRegion < m_regions.size())
            emit regionClicked(m_regions[m_hoverRegion].key, m_regions[m_hoverRegion].label);
        else
            emit regionClicked(m_card->pattern()->explainKey(), m_card->pattern()->name());
        return;
    }
    const QString uid = layerAt(c, false);
    emit layerClicked(uid);
    if (uid.isEmpty())
        return;
    const LayerInstance *li = m_card->findLayer(uid);
    const LayerType *t = li ? LayerRegistry::find(li->type) : nullptr;
    if (!t || !findProp(t->fullSchema(), QStringLiteral("x")))
        return;
    const QVariantMap props = withDefaults(t->fullSchema(), li->props);
    m_dragging = true;
    m_dragUid = uid;
    m_dragStartCard = c;
    m_dragStartPos = QPointF(num(props, QStringLiteral("x"), 50), num(props, QStringLiteral("y"), 50));
    setCursor(Qt::ClosedHandCursor);
}

void PreviewWidget::mouseMoveEvent(QMouseEvent *e)
{
    if (m_panning) {
        m_pan = m_panStart + QPointF(e->pos() - m_pressWidget);
        update();
        return;
    }
    if (m_dragging && m_card) {
        const QPointF c = toCard(e->position());
        const QSizeF cs = cardSize();
        double nx = m_dragStartPos.x() + (c.x() - m_dragStartCard.x()) / cs.width() * 100.0;
        double ny = m_dragStartPos.y() + (c.y() - m_dragStartCard.y()) / cs.height() * 100.0;
        // Snap to centre lines (within 1%) unless Shift is held.
        if (!(e->modifiers() & Qt::ShiftModifier)) {
            if (std::fabs(nx - 50) < 1.0) nx = 50;
            if (std::fabs(ny - 50) < 1.0) ny = 50;
        }
        nx = std::round(nx * 10) / 10;
        ny = std::round(ny * 10) / 10;
        emit layerMoved(m_dragUid, nx, ny, false);
        return;
    }
    updateHover(e->position());
}

void PreviewWidget::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_panning) {
        m_panning = false;
        setCursor(Qt::ArrowCursor);
        return;
    }
    if (m_dragging) {
        m_dragging = false;
        const QPointF c = toCard(e->position());
        if ((e->pos() - m_pressWidget).manhattanLength() > 2) {
            const QSizeF cs = cardSize();
            double nx = m_dragStartPos.x() + (c.x() - m_dragStartCard.x()) / cs.width() * 100.0;
            double ny = m_dragStartPos.y() + (c.y() - m_dragStartCard.y()) / cs.height() * 100.0;
            if (!(e->modifiers() & Qt::ShiftModifier)) {
                if (std::fabs(nx - 50) < 1.0) nx = 50;
                if (std::fabs(ny - 50) < 1.0) ny = 50;
            }
            emit layerMoved(m_dragUid, std::round(nx * 10) / 10, std::round(ny * 10) / 10, true);
        }
        setCursor(Qt::OpenHandCursor);
    }
}

void PreviewWidget::leaveEvent(QEvent *)
{
    emit hoverInfo(QString());
    m_hoverRegion = -1;
    m_hoverLayer.clear();
    update();
}

void PreviewWidget::wheelEvent(QWheelEvent *e)
{
    // Ctrl + wheel toggles between fit and 1:1.
    if (e->modifiers() & Qt::ControlModifier) {
        setZoomFit(e->angleDelta().y() < 0);
        e->accept();
    }
}
