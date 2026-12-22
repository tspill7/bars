#pragma once

#include "cardtemplate.h"
#include "protection.h"
#include "region.h"
#include "renderer.h"

#include <QElapsedTimer>
#include <QPointer>
#include <QTimer>
#include <QWidget>

// The editor canvas: shows the card, reads back exact code values under the cursor,
// lets you click regions to have them explained, and drag layers into position.
class PreviewWidget : public QWidget
{
    Q_OBJECT
public:
    explicit PreviewWidget(QWidget *parent = nullptr);

    void setCard(const bars::CardTemplate *card, quint64 revision);
    void setSelectedLayer(const QString &uid);
    void setExplainMode(bool on);
    bool explainMode() const { return m_explain; }
    void setPlaying(bool on);
    bool playing() const { return m_playing; }
    void setExpandNarrow(bool on);
    void setZoomFit(bool fit);
    bool zoomFit() const { return m_fit; }
    void setWarnings(const QVector<bars::ProtectionWarning> &w);
    double animationTime() const;
    bars::ImageCache &imageCache() { return m_fullRenderer.images(); }

signals:
    void regionClicked(const QString &key, const QString &label);
    void layerClicked(const QString &uid);
    void layerMoved(const QString &uid, double xPercent, double yPercent, bool finished);
    void hoverInfo(const QString &text);

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
    void wheelEvent(QWheelEvent *) override;

private:
    QSize cardSize() const;
    QRectF imageRect() const;
    QPointF toCard(const QPointF &w) const;
    QRectF toWidget(const QRectF &cardRect) const;
    void renderDisplay();
    const QImage &fullResImage();
    QString layerAt(const QPointF &cardPt, bool forExplain, QString *type = nullptr) const;
    QRectF layerBounds(const QString &uid) const;
    void updateHover(const QPointF &widgetPt);
    void updateTimer();

    const bars::CardTemplate *m_card = nullptr;
    quint64 m_revision = 0;
    bars::Renderer m_renderer;      // display-size frames
    bars::Renderer m_fullRenderer;  // full-resolution frames for the code-value inspector
    QImage m_display;
    QImage m_full;
    quint64 m_fullRevision = ~0ull;
    QVector<bars::Region> m_regions;
    QSize m_regionsSize;
    QVector<bars::ProtectionWarning> m_warnings;

    QString m_selected;
    bool m_explain = false;
    bool m_playing = true;
    bool m_expand = true;
    bool m_fit = true;
    QPointF m_pan;

    QTimer m_timer;
    QElapsedTimer m_clock;
    double m_frozenTime = 0.0;

    // Interaction
    bool m_dragging = false;
    bool m_panning = false;
    QString m_dragUid;
    QPointF m_dragStartCard;
    QPointF m_dragStartPos; // layer x/y percent at press
    QPointF m_panStart;
    QPoint m_pressWidget;
    int m_hoverRegion = -1;
    QString m_hoverLayer;
    QString m_hoverLabel;
};
