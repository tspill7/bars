#pragma once

#include "cardtemplate.h"

#include <QStringList>
#include <QVector>

namespace bars {

class ImageCache;

// A layer that covers measurement areas of the pattern (bars, PLUGE, ramps ...).
struct ProtectionWarning {
    QString layerUid;
    QString layerName;
    QStringList areas; // labels of covered regions (deduplicated)
    QString message;   // plain-language summary
};

QVector<ProtectionWarning> checkProtection(const CardTemplate &tpl, QSize size, ImageCache *images);

} // namespace bars
