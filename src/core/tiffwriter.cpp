#include "tiffwriter.h"

#include <algorithm>
#include <cmath>
#include <QRgba64>
#include <QSaveFile>
#include <QtEndian>
#include <vector>

namespace bars {

namespace {
struct Entry {
    quint16 tag;
    quint16 type;   // 2 = ASCII, 3 = SHORT, 4 = LONG, 5 = RATIONAL
    quint32 count;
    QByteArray data; // little-endian value bytes
};

QByteArray u16(quint16 v) { QByteArray b(2, 0); qToLittleEndian(v, b.data()); return b; }
QByteArray u32(quint32 v) { QByteArray b(4, 0); qToLittleEndian(v, b.data()); return b; }
} // namespace

bool writeTiff(const QImage &img, const QString &path, const QString &description, QString *error)
{
    if (img.isNull()) {
        if (error) *error = QStringLiteral("Empty image");
        return false;
    }
    const bool deep = img.depth() == 64;
    const quint32 w = quint32(img.width()), h = quint32(img.height());
    const quint32 bytesPerSample = deep ? 2 : 1;
    const quint64 dataSize = quint64(w) * h * 3 * bytesPerSample;
    if (dataSize > 0xF0000000ull) {
        if (error) *error = QStringLiteral("Image too large for TIFF");
        return false;
    }

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = f.errorString();
        return false;
    }

    // Header: little-endian, magic 42, IFD offset (after pixel data, word aligned).
    const quint32 dataOffset = 8;
    quint32 ifdOffset = dataOffset + quint32(dataSize);
    if (ifdOffset % 2) ifdOffset += 1;
    f.write("II", 2);
    f.write(u16(42));
    f.write(u32(ifdOffset));

    // Pixel data, one row at a time.
    std::vector<char> row(static_cast<size_t>(w) * 3 * bytesPerSample);
    for (quint32 y = 0; y < h; ++y) {
        if (deep) {
            const auto *src = reinterpret_cast<const QRgba64 *>(img.constScanLine(int(y)));
            for (quint32 x = 0; x < w; ++x) {
                qToLittleEndian(src[x].red(), row.data() + x * 6);
                qToLittleEndian(src[x].green(), row.data() + x * 6 + 2);
                qToLittleEndian(src[x].blue(), row.data() + x * 6 + 4);
            }
        } else {
            const auto *src = reinterpret_cast<const QRgb *>(img.constScanLine(int(y)));
            for (quint32 x = 0; x < w; ++x) {
                row[x * 3] = char(qRed(src[x]));
                row[x * 3 + 1] = char(qGreen(src[x]));
                row[x * 3 + 2] = char(qBlue(src[x]));
            }
        }
        f.write(row.data(), qint64(row.size()));
    }
    if ((dataOffset + dataSize) % 2)
        f.write("\0", 1);

    QByteArray desc = description.toUtf8();
    desc.append('\0');
    QByteArray software = QByteArrayLiteral("Bars test card generator");
    software.append('\0');
    QByteArray bps = u16(quint16(bytesPerSample * 8)) + u16(quint16(bytesPerSample * 8)) + u16(quint16(bytesPerSample * 8));
    QByteArray res = u32(72) + u32(1);

    std::vector<Entry> entries = {
        {256, 4, 1, u32(w)},
        {257, 4, 1, u32(h)},
        {258, 3, 3, bps},
        {259, 3, 1, u16(1) + u16(0)},
        {262, 3, 1, u16(2) + u16(0)},
        {270, 2, quint32(desc.size()), desc},
        {273, 4, 1, u32(dataOffset)},
        {277, 3, 1, u16(3) + u16(0)},
        {278, 4, 1, u32(h)},
        {279, 4, 1, u32(quint32(dataSize))},
        {282, 5, 1, res},
        {283, 5, 1, res},
        {284, 3, 1, u16(1) + u16(0)},
        {296, 3, 1, u16(2) + u16(0)},
        {305, 2, quint32(software.size()), software},
    };

    // IFD: count, entries (12 bytes each), next IFD offset; overflow values follow.
    const quint32 ifdSize = 2 + quint32(entries.size()) * 12 + 4;
    quint32 extraOffset = ifdOffset + ifdSize;
    QByteArray ifd, extra;
    ifd += u16(quint16(entries.size()));
    for (const Entry &e : entries) {
        ifd += u16(e.tag);
        ifd += u16(e.type);
        ifd += u32(e.count);
        if (e.data.size() <= 4) {
            QByteArray v = e.data;
            v.append(QByteArray(4 - v.size(), 0));
            ifd += v;
        } else {
            ifd += u32(extraOffset + quint32(extra.size()));
            extra += e.data;
            if (extra.size() % 2) extra.append('\0');
        }
    }
    ifd += u32(0);
    f.write(ifd);
    f.write(extra);
    if (!f.commit()) {
        if (error) *error = f.errorString();
        return false;
    }
    return true;
}

} // namespace bars
