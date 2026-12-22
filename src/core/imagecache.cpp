#include "imagecache.h"

#include <algorithm>
#include <QBuffer>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QRgba64>
#include <QSvgRenderer>
#include <cmath>
#include <vector>

namespace bars {

QByteArray ImageCache::loadBytes(const QString &src, QString *mime)
{
    if (src.startsWith(QLatin1String("data:"))) {
        const int comma = src.indexOf(QLatin1Char(','));
        if (comma < 0)
            return {};
        const QString header = src.mid(5, comma - 5);
        if (mime)
            *mime = header.section(QLatin1Char(';'), 0, 0);
        const QByteArray payload = src.mid(comma + 1).toLatin1();
        return header.contains(QLatin1String("base64")) ? QByteArray::fromBase64(payload) : QByteArray::fromPercentEncoding(payload);
    }
    QString path = src;
    if (src.startsWith(QLatin1String("builtin:")))
        path = QStringLiteral(":/bars/") + src.mid(8) + QStringLiteral(".svg");
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    if (mime)
        *mime = path.endsWith(QLatin1String(".svg"), Qt::CaseInsensitive) ? QStringLiteral("image/svg+xml") : QString();
    return f.readAll();
}

QString ImageCache::toDataUri(const QString &filePath, QString *error)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = QStringLiteral("Cannot open %1").arg(filePath);
        return {};
    }
    const QByteArray data = f.readAll();
    QString mime = QStringLiteral("image/png");
    const QString ext = QFileInfo(filePath).suffix().toLower();
    if (ext == QLatin1String("svg")) mime = QStringLiteral("image/svg+xml");
    else if (ext == QLatin1String("jpg") || ext == QLatin1String("jpeg")) mime = QStringLiteral("image/jpeg");
    else if (ext == QLatin1String("webp")) mime = QStringLiteral("image/webp");
    return QStringLiteral("data:%1;base64,%2").arg(mime, QString::fromLatin1(data.toBase64()));
}

static QString keyFor(const QString &src)
{
    if (src.size() < 256)
        return src;
    return QString::fromLatin1(QCryptographicHash::hash(src.toUtf8(), QCryptographicHash::Sha1).toHex());
}

const ImageCache::Source &ImageCache::source(const QString &src)
{
    const QString key = keyFor(src);
    auto it = m_sources.find(key);
    if (it != m_sources.end())
        return *it;
    Source s;
    QString mime;
    const QByteArray bytes = loadBytes(src, &mime);
    if (!bytes.isEmpty()) {
        const QByteArray head = bytes.left(256).trimmed();
        s.svg = mime.contains(QLatin1String("svg")) || head.startsWith("<svg") ||
                (head.startsWith("<?xml") && bytes.left(2048).contains("<svg"));
        if (s.svg) {
            QSvgRenderer r(bytes);
            if (r.isValid()) {
                s.ok = true;
                s.svgData = bytes;
                s.size = r.defaultSize().isValid() ? QSizeF(r.defaultSize()) : r.viewBoxF().size();
                if (s.size.isEmpty())
                    s.size = QSizeF(100, 100);
            }
        } else {
            s.raster = QImage::fromData(bytes);
            if (!s.raster.isNull()) {
                s.ok = true;
                s.raster = s.raster.convertToFormat(QImage::Format_ARGB32);
                s.size = s.raster.size();
            }
        }
    }
    return *m_sources.insert(key, s);
}

bool ImageCache::isLoadable(const QString &src) { return !src.isEmpty() && source(src).ok; }

double ImageCache::aspect(const QString &src)
{
    if (src.isEmpty())
        return 1.0;
    const Source &s = source(src);
    if (!s.ok || s.size.height() <= 0)
        return 1.0;
    return s.size.width() / s.size.height();
}

QImage ImageCache::get(const QString &src, int targetHeight, const SignalFormat &fmt)
{
    if (src.isEmpty() || targetHeight <= 0)
        return {};
    const Source &s = source(src);
    if (!s.ok)
        return {};
    targetHeight = std::min(targetHeight, 8192);
    const QString key = QStringLiteral("%1|%2|%3|%4").arg(keyFor(src)).arg(targetHeight).arg(fmt.bits).arg(rangeId(fmt.range));
    auto it = m_scaled.find(key);
    if (it != m_scaled.end())
        return *it;
    if (m_scaled.size() > 48)
        m_scaled.clear();

    const int targetWidth = std::max(1, int(std::lround(targetHeight * s.size.width() / s.size.height())));
    QImage scaled;
    if (s.svg) {
        scaled = QImage(targetWidth, targetHeight, QImage::Format_ARGB32_Premultiplied);
        scaled.fill(Qt::transparent);
        QSvgRenderer r(s.svgData);
        QPainter p(&scaled);
        p.setRenderHint(QPainter::Antialiasing);
        r.render(&p, QRectF(0, 0, targetWidth, targetHeight));
        p.end();
        scaled = scaled.convertToFormat(QImage::Format_ARGB32);
    } else {
        scaled = s.raster.scaled(targetWidth, targetHeight, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                     .convertToFormat(QImage::Format_ARGB32);
    }

    // Map each 8-bit display value v to the code for level v/255 in the target format.
    std::vector<int> lut(256, 0);
    for (int v = 0; v < 256; ++v)
        lut[size_t(v)] = fmt.encode(v / 255.0);

    QImage out;
    if (fmt.bits <= 8) {
        out = QImage(scaled.size(), QImage::Format_ARGB32);
        for (int y = 0; y < scaled.height(); ++y) {
            const auto *src = reinterpret_cast<const quint32 *>(scaled.constScanLine(y));
            auto *dst = reinterpret_cast<quint32 *>(out.scanLine(y));
            for (int x = 0; x < scaled.width(); ++x) {
                const QRgb c = src[x];
                dst[x] = qRgba(lut[size_t(qRed(c))], lut[size_t(qGreen(c))], lut[size_t(qBlue(c))], qAlpha(c));
            }
        }
        out = out.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    } else {
        const int sh = fmt.containerShift();
        out = QImage(scaled.size(), QImage::Format_RGBA64);
        for (int y = 0; y < scaled.height(); ++y) {
            const auto *src = reinterpret_cast<const quint32 *>(scaled.constScanLine(y));
            auto *dst = reinterpret_cast<QRgba64 *>(out.scanLine(y));
            for (int x = 0; x < scaled.width(); ++x) {
                const QRgb c = src[x];
                dst[x] = QRgba64::fromRgba64(quint16(lut[size_t(qRed(c))] << sh), quint16(lut[size_t(qGreen(c))] << sh),
                                             quint16(lut[size_t(qBlue(c))] << sh), quint16(qAlpha(c) * 257));
            }
        }
        out = out.convertToFormat(QImage::Format_RGBA64_Premultiplied);
    }
    m_scaled.insert(key, out);
    return out;
}

void ImageCache::clear()
{
    m_sources.clear();
    m_scaled.clear();
}

} // namespace bars
