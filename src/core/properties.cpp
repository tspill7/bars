#include "properties.h"

#include <algorithm>
#include <cmath>

namespace bars {

PropDef numberProp(const QString &key, const QString &label, double def, double min, double max, double step,
                   const QString &unit)
{
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = PropType::Number;
    p.def = def;
    p.min = min;
    p.max = max;
    p.step = step;
    p.unit = unit;
    return p;
}

PropDef intProp(const QString &key, const QString &label, int def, int min, int max, const QString &unit)
{
    PropDef p = numberProp(key, label, def, min, max, 1, unit);
    p.type = PropType::Int;
    p.def = def;
    return p;
}

PropDef boolProp(const QString &key, const QString &label, bool def)
{
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = PropType::Bool;
    p.def = def;
    return p;
}

PropDef enumProp(const QString &key, const QString &label, const QString &def, const QStringList &ids,
                 const QStringList &labels)
{
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = PropType::Enum;
    p.def = def;
    p.options = ids;
    p.optionLabels = labels.isEmpty() ? ids : labels;
    return p;
}

PropDef colorProp(const QString &key, const QString &label, const QString &def)
{
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = PropType::Color;
    p.def = def;
    return p;
}

PropDef textProp(const QString &key, const QString &label, const QString &def, bool multiline)
{
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = PropType::Text;
    p.def = def;
    p.multiline = multiline;
    return p;
}

PropDef fontProp(const QString &key, const QString &label, const QString &def)
{
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = PropType::Font;
    p.def = def;
    return p;
}

PropDef imageProp(const QString &key, const QString &label, const QString &def)
{
    PropDef p;
    p.key = key;
    p.label = label;
    p.type = PropType::Image;
    p.def = def;
    return p;
}

PropDef &withHelp(PropDef &p, const QString &help)
{
    p.help = help;
    return p;
}

QVariantMap withDefaults(const Schema &schema, const QVariantMap &values)
{
    QVariantMap out = values;
    for (const PropDef &p : schema) {
        if (!out.contains(p.key))
            out.insert(p.key, p.def);
    }
    return out;
}

const PropDef *findProp(const Schema &schema, const QString &key)
{
    for (const PropDef &p : schema)
        if (p.key == key)
            return &p;
    return nullptr;
}

bool isPropVisible(const PropDef &p, const QVariantMap &values)
{
    if (p.visibleIf.isEmpty())
        return true;
    const int eq = p.visibleIf.indexOf(QLatin1Char('='));
    if (eq < 0)
        return values.value(p.visibleIf).toBool();
    const QString key = p.visibleIf.left(eq);
    const QStringList allowed = p.visibleIf.mid(eq + 1).split(QLatin1Char('|'));
    return allowed.contains(values.value(key).toString());
}

double num(const QVariantMap &m, const QString &key, double fallback)
{
    bool ok = false;
    const double v = m.value(key).toDouble(&ok);
    return (ok && std::isfinite(v)) ? v : fallback;
}

int integer(const QVariantMap &m, const QString &key, int fallback)
{
    bool ok = false;
    const double v = m.value(key).toDouble(&ok);
    return ok ? int(std::lround(v)) : fallback;
}

bool flag(const QVariantMap &m, const QString &key, bool fallback)
{
    return m.contains(key) ? m.value(key).toBool() : fallback;
}

QString str(const QVariantMap &m, const QString &key, const QString &fallback)
{
    return m.contains(key) ? m.value(key).toString() : fallback;
}

} // namespace bars
