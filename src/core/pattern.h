#pragma once

#include "canvas.h"
#include "properties.h"
#include "region.h"

#include <QVector>
#include <memory>

namespace bars {

// A background test pattern. Patterns are stateless: their settings live in a QVariantMap
// described by schema(), so templates can store them as JSON and the inspector can build
// its controls automatically.
class Pattern
{
public:
    virtual ~Pattern() = default;
    virtual QString id() const = 0;
    virtual QString name() const = 0;
    virtual QString category() const = 0;
    virtual QString explainKey() const { return QStringLiteral("pattern.") + id(); }
    virtual Schema schema() const = 0;
    // Render the pattern at exact code values. `props` already has defaults applied.
    virtual void render(Canvas &canvas, const QVariantMap &props) const = 0;
    // Named regions for the given size.
    virtual QVector<Region> regions(QSize size, const QVariantMap &props) const = 0;
};

class PatternRegistry
{
public:
    static const QVector<const Pattern *> &all();
    static const Pattern *find(const QString &id);
};

// Helpers shared by pattern implementations.
namespace px {
// Scale an x coordinate defined on a reference width (e.g. 1920) to `width`, rounding edges
// so adjacent regions tile exactly.
int scaleEdge(int ref, int refSize, int size);
}

// Registration (one per implementation file).
void registerBarsPatterns(QVector<const Pattern *> &list);
void registerBasicPatterns(QVector<const Pattern *> &list);
void registerGeometryPatterns(QVector<const Pattern *> &list);

} // namespace bars
