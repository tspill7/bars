#pragma once

#include <QImage>
#include <QString>

namespace bars {

// Minimal baseline TIFF writer: uncompressed RGB, 8 bits (from RGB32 images) or
// 16 bits per sample (from RGBX64/RGBA64 images). No extra Qt plugin needed.
bool writeTiff(const QImage &img, const QString &path, const QString &description, QString *error = nullptr);

} // namespace bars
