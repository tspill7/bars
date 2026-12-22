#include "brandkit.h"

#include <algorithm>
#include <cmath>
#include <QFontDatabase>
#include <QGuiApplication>

namespace bars {

QStringList BrandKit::colorSlots()
{
    return {QStringLiteral("primary"), QStringLiteral("secondary"), QStringLiteral("accent"), QStringLiteral("text"),
            QStringLiteral("background")};
}

QStringList BrandKit::colorSlotLabels()
{
    return {QStringLiteral("Primary"), QStringLiteral("Secondary"), QStringLiteral("Accent"), QStringLiteral("Text"),
            QStringLiteral("Background")};
}

QColor BrandKit::color(const QString &slot) const
{
    if (slot == QLatin1String("primary")) return primary;
    if (slot == QLatin1String("secondary")) return secondary;
    if (slot == QLatin1String("accent")) return accent;
    if (slot == QLatin1String("text")) return text;
    if (slot == QLatin1String("background")) return background;
    return primary;
}

void BrandKit::setColor(const QString &slot, const QColor &c)
{
    if (slot == QLatin1String("primary")) primary = c;
    else if (slot == QLatin1String("secondary")) secondary = c;
    else if (slot == QLatin1String("accent")) accent = c;
    else if (slot == QLatin1String("text")) text = c;
    else if (slot == QLatin1String("background")) background = c;
}

QString BrandKit::fontFamily() const
{
    if (!font.isEmpty())
        return font;
    if (qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        return QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
    return QString();
}

QJsonObject BrandKit::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("name")] = name;
    for (const QString &s : colorSlots())
        o[s] = color(s).name(QColor::HexRgb);
    o[QStringLiteral("font")] = font;
    o[QStringLiteral("logo")] = logo;
    o[QStringLiteral("logoAlt")] = logoAlt;
    return o;
}

BrandKit BrandKit::fromJson(const QJsonObject &o)
{
    BrandKit k;
    k.name = o.value(QStringLiteral("name")).toString(k.name);
    for (const QString &s : colorSlots()) {
        const QColor c(o.value(s).toString());
        if (c.isValid())
            k.setColor(s, c);
    }
    k.font = o.value(QStringLiteral("font")).toString();
    k.logo = o.value(QStringLiteral("logo")).toString(k.logo);
    k.logoAlt = o.value(QStringLiteral("logoAlt")).toString();
    return k;
}

} // namespace bars
