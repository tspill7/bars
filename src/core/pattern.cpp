#include "pattern.h"

#include <algorithm>
#include <cmath>

namespace bars {

const QVector<const Pattern *> &PatternRegistry::all()
{
    static const QVector<const Pattern *> list = [] {
        QVector<const Pattern *> l;
        registerBarsPatterns(l);
        registerBasicPatterns(l);
        registerGeometryPatterns(l);
        return l;
    }();
    return list;
}

const Pattern *PatternRegistry::find(const QString &id)
{
    for (const Pattern *p : all())
        if (p->id() == id)
            return p;
    return nullptr;
}

namespace px {
int scaleEdge(int ref, int refSize, int size)
{
    return int(std::floor(double(ref) * double(size) / double(refSize) + 0.5));
}
} // namespace px

} // namespace bars
