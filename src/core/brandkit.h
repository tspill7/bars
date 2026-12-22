#pragma once

#include <QColor>
#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace bars {

// A set of brand assets that layers can refer to ("brand:primary", "brand:logo", font "brand").
// Swapping the kit re-brands every layer that uses these references.
struct BrandKit {
    QString name = QStringLiteral("Generic");
    QColor primary = QColor(0xE8, 0xE8, 0xE8);
    QColor secondary = QColor(0x1B, 0x22, 0x2C);
    QColor accent = QColor(0xFF, 0xB0, 0x00);
    QColor text = QColor(0xFF, 0xFF, 0xFF);
    QColor background = QColor(0x00, 0x00, 0x00);
    QString font;                                   // empty = system default sans
    QString logo = QStringLiteral("builtin:bars");  // image source
    QString logoAlt;                                // secondary mark (e.g. a client logo)

    static QStringList colorSlots();      // ids: primary, secondary, accent, text, background
    static QStringList colorSlotLabels();
    QColor color(const QString &slot) const;
    void setColor(const QString &slot, const QColor &c);
    QString fontFamily() const;           // resolved family name

    QJsonObject toJson() const;
    static BrandKit fromJson(const QJsonObject &o);
};

} // namespace bars
