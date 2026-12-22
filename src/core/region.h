#pragma once

#include <QRect>
#include <QString>

namespace bars {

// A named area of a pattern. Used for click-to-explain, the code-value inspector and
// protected measurement zones.
struct Region {
    QString key;     // explanation key, e.g. "rp219.pluge"
    QString label;   // shown to the user, e.g. "PLUGE −2%"
    QRect rect;      // in pixels for the size the regions were requested at
    bool measurement = true; // branding should not cover this area
};

} // namespace bars
