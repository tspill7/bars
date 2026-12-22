#pragma once

#include "brandkit.h"
#include "layer.h"
#include "signalformat.h"

#include <QJsonObject>
#include <QString>
#include <QVariantMap>
#include <QVector>

namespace bars {

class Pattern;

struct VideoFormat {
    int width = 1920;
    int height = 1080;
    int fpsNum = 50;
    int fpsDen = 1;
    bool interlaced = false;

    double fps() const { return double(fpsNum) / double(fpsDen); }
    bool isDropFrameRate() const { return fpsDen == 1001 && (fpsNum == 30000 || fpsNum == 60000); }
    QString rateLabel() const;  // "50", "59.94"
    QString label() const;      // "1080p50", "2160p59.94", "1920×1200p60"
    QSize size() const { return {width, height}; }

    struct Rate { int num; int den; QString label; };
    static QVector<Rate> rates();
    struct Preset { QString label; int width; int height; };
    static QVector<Preset> sizePresets();
};

// Everything that defines one test card: format, signal, background pattern, layers,
// brand kit and the free-text fields used by tokens.
struct CardTemplate {
    QString name = QStringLiteral("Untitled card");
    VideoFormat format;
    SignalFormat signal;
    QString patternId = QStringLiteral("smpte_rp219");
    QVariantMap patternProps;
    QVector<LayerInstance> layers; // bottom to top
    BrandKit brand;
    QVariantMap fields;            // show, venue, client, notes, custom...

    const Pattern *pattern() const;
    QVariantMap resolvedPatternProps() const; // with defaults

    QJsonObject toJson() const;
    static CardTemplate fromJson(const QJsonObject &o);
    bool save(const QString &path, QString *error = nullptr) const;
    static bool load(const QString &path, CardTemplate *out, QString *error = nullptr);

    // Find a layer (searching children) by uid. Returns nullptr if missing.
    LayerInstance *findLayer(const QString &uid);
    const LayerInstance *findLayer(const QString &uid) const;
    bool removeLayer(const QString &uid);

    static QStringList standardFields();      // show, venue, client, notes
    static QStringList standardFieldLabels();
};

} // namespace bars
