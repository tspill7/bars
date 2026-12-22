#pragma once

#include "cardtemplate.h"

#include <QVector>

namespace bars {

struct Preset {
    QString category;
    CardTemplate card;
};

// Ready-made cards shown in the library.
QVector<Preset> builtinPresets();
CardTemplate defaultCard();

} // namespace bars
