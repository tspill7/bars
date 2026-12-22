#pragma once

#include <QColor>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVariantMap>
#include <QVector>

namespace bars {

enum class PropType {
    Number,  // double, with min/max/step and optional unit
    Int,     // integer
    Bool,
    Enum,    // one of options (stored as option id)
    Color,   // "#rrggbb" or "brand:<slot>"
    Text,    // single or multi-line text, may contain {tokens}
    Font,    // "brand" or a font family name
    Image,   // "brand:logo", "builtin:<name>", data URI or file path
};

// Skill level at which a property is shown in the inspector.
enum SkillLevel { Basic = 0, Operator = 1, Engineer = 2 };

struct PropDef {
    QString key;
    QString label;
    PropType type = PropType::Number;
    QVariant def;
    double min = 0.0;
    double max = 100.0;
    double step = 1.0;
    QString unit;
    QStringList options;      // Enum ids
    QStringList optionLabels; // Enum display labels
    QString help;             // short tooltip
    int level = Basic;
    QString group;            // inspector section
    QString visibleIf;        // "key=value1|value2" or "key" (bool true)
    bool multiline = false;
};

using Schema = QVector<PropDef>;

// Small fluent helpers to keep schema declarations readable.
PropDef numberProp(const QString &key, const QString &label, double def, double min, double max,
                   double step = 1.0, const QString &unit = QString());
PropDef intProp(const QString &key, const QString &label, int def, int min, int max, const QString &unit = QString());
PropDef boolProp(const QString &key, const QString &label, bool def);
PropDef enumProp(const QString &key, const QString &label, const QString &def, const QStringList &ids,
                 const QStringList &labels);
PropDef colorProp(const QString &key, const QString &label, const QString &def);
PropDef textProp(const QString &key, const QString &label, const QString &def, bool multiline = false);
PropDef fontProp(const QString &key, const QString &label, const QString &def = QStringLiteral("brand"));
PropDef imageProp(const QString &key, const QString &label, const QString &def);

PropDef &withHelp(PropDef &p, const QString &help);

// Fill in defaults for any missing keys.
QVariantMap withDefaults(const Schema &schema, const QVariantMap &values);
const PropDef *findProp(const Schema &schema, const QString &key);
bool isPropVisible(const PropDef &p, const QVariantMap &values);

double num(const QVariantMap &m, const QString &key, double fallback = 0.0);
int integer(const QVariantMap &m, const QString &key, int fallback = 0);
bool flag(const QVariantMap &m, const QString &key, bool fallback = false);
QString str(const QVariantMap &m, const QString &key, const QString &fallback = QString());

} // namespace bars
