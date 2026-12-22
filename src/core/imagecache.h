#pragma once

#include "signalformat.h"

#include <QByteArray>
#include <QHash>
#include <QImage>
#include <QSizeF>
#include <QString>

namespace bars {

// Loads logos and other images (PNG, JPEG, SVG; from files, "builtin:<name>" resources or
// embedded data URIs) and converts them into the code-value space of a signal format, so
// branding lands on exactly the right levels in narrow- and full-range outputs.
class ImageCache
{
public:
    // Image scaled to the given height (aspect kept), converted for fmt, premultiplied.
    // Returns a null image if the source cannot be loaded.
    QImage get(const QString &source, int targetHeight, const SignalFormat &fmt);
    // Natural width/height ratio of the source (1.0 if unknown).
    double aspect(const QString &source);
    bool isLoadable(const QString &source);

    static QByteArray loadBytes(const QString &source, QString *mime = nullptr);
    static QString toDataUri(const QString &filePath, QString *error = nullptr);
    void clear();

private:
    struct Source {
        bool ok = false;
        bool svg = false;
        QByteArray svgData;
        QImage raster;
        QSizeF size;
    };
    const Source &source(const QString &src);

    QHash<QString, Source> m_sources;
    QHash<QString, QImage> m_scaled;
};

} // namespace bars
