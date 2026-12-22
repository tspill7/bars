#pragma once

#include "cardtemplate.h"
#include "imagecache.h"

#include <QDateTime>
#include <QImage>

namespace bars {

struct RenderTarget {
    QSize size;          // pixels to render
    SignalFormat fmt;    // code values to produce
    QString outputName;  // for the {output} token
    bool editorHints = false;
    QSize tokenSize;     // size reported by {format}/{resolution}; defaults to size
};

// Renders cards. The same renderer feeds the editor preview, live outputs and file export,
// so what you export is exactly what goes to air. The pattern layer is cached; layers are
// drawn on top each frame (cheap), and fully static cards are cached whole when a revision
// number is supplied.
class Renderer
{
public:
    QImage render(const CardTemplate &tpl, const RenderTarget &target, double timeSec,
                  const QDateTime &now = QDateTime::currentDateTime(), quint64 revision = 0);
    static bool isAnimated(const CardTemplate &tpl);
    PaintContext paintContext(const CardTemplate &tpl, const RenderTarget &target, double timeSec, const QDateTime &now);
    ImageCache &images() { return m_images; }
    void clearCaches();

private:
    const QImage &patternImage(const CardTemplate &tpl, const RenderTarget &target);

    ImageCache m_images;
    QString m_patternKey;
    QImage m_pattern;
    QString m_fullKey;
    QImage m_full;
};

} // namespace bars
