#include "cardtemplate.h"

#include "pattern.h"

#include <algorithm>
#include <cmath>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>

namespace bars {

QString VideoFormat::rateLabel() const
{
    if (fpsDen == 1)
        return QString::number(fpsNum);
    return QString::number(fps(), 'f', 3).remove(QRegularExpression(QStringLiteral("0+$"))).remove(QRegularExpression(QStringLiteral("\\.$")));
}

QString VideoFormat::label() const
{
    const QString scan = interlaced ? QStringLiteral("i") : QStringLiteral("p");
    // Interlaced formats are conventionally labelled with the field rate (1080i50 = 25 frames/s).
    const QString rate = interlaced ? VideoFormat{width, height, fpsNum * 2, fpsDen, false}.rateLabel() : rateLabel();
    const bool standard16x9 = (width * 9 == height * 16) && (height == 720 || height == 1080 || height == 2160 || height == 4320);
    if (standard16x9)
        return QStringLiteral("%1%2%3").arg(height).arg(scan, rate);
    return QStringLiteral("%1×%2%3%4").arg(width).arg(height).arg(scan, rate);
}

QVector<VideoFormat::Rate> VideoFormat::rates()
{
    return {{24000, 1001, QStringLiteral("23.976")}, {24, 1, QStringLiteral("24")},       {25, 1, QStringLiteral("25")},
            {30000, 1001, QStringLiteral("29.97")},  {30, 1, QStringLiteral("30")},       {48, 1, QStringLiteral("48")},
            {50, 1, QStringLiteral("50")},           {60000, 1001, QStringLiteral("59.94")}, {60, 1, QStringLiteral("60")},
            {100, 1, QStringLiteral("100")},         {120000, 1001, QStringLiteral("119.88")}, {120, 1, QStringLiteral("120")}};
}

QVector<VideoFormat::Preset> VideoFormat::sizePresets()
{
    return {{QStringLiteral("HD 720 (1280×720)"), 1280, 720},
            {QStringLiteral("HD 1080 (1920×1080)"), 1920, 1080},
            {QStringLiteral("UHD 4K (3840×2160)"), 3840, 2160},
            {QStringLiteral("DCI 2K (2048×1080)"), 2048, 1080},
            {QStringLiteral("DCI 4K (4096×2160)"), 4096, 2160},
            {QStringLiteral("8K (7680×4320)"), 7680, 4320},
            {QStringLiteral("WUXGA (1920×1200)"), 1920, 1200},
            {QStringLiteral("SD PAL (720×576)"), 720, 576},
            {QStringLiteral("SD NTSC (720×486)"), 720, 486}};
}

const Pattern *CardTemplate::pattern() const
{
    const Pattern *p = PatternRegistry::find(patternId);
    return p ? p : PatternRegistry::all().first();
}

QVariantMap CardTemplate::resolvedPatternProps() const { return withDefaults(pattern()->schema(), patternProps); }

QJsonObject CardTemplate::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("bars")] = 1;
    o[QStringLiteral("name")] = name;
    QJsonObject f;
    f[QStringLiteral("width")] = format.width;
    f[QStringLiteral("height")] = format.height;
    f[QStringLiteral("fpsNum")] = format.fpsNum;
    f[QStringLiteral("fpsDen")] = format.fpsDen;
    f[QStringLiteral("interlaced")] = format.interlaced;
    o[QStringLiteral("format")] = f;
    QJsonObject s;
    s[QStringLiteral("colorimetry")] = colorimetryId(signal.colorimetry);
    s[QStringLiteral("range")] = rangeId(signal.range);
    s[QStringLiteral("bitDepth")] = signal.bits;
    o[QStringLiteral("signal")] = s;
    QJsonObject p;
    p[QStringLiteral("type")] = patternId;
    p[QStringLiteral("props")] = QJsonObject::fromVariantMap(patternProps);
    o[QStringLiteral("pattern")] = p;
    QJsonArray ls;
    for (const LayerInstance &l : layers)
        ls.append(l.toJson());
    o[QStringLiteral("layers")] = ls;
    o[QStringLiteral("brand")] = brand.toJson();
    o[QStringLiteral("fields")] = QJsonObject::fromVariantMap(fields);
    return o;
}

CardTemplate CardTemplate::fromJson(const QJsonObject &o)
{
    CardTemplate t;
    t.name = o.value(QStringLiteral("name")).toString(t.name);
    const QJsonObject f = o.value(QStringLiteral("format")).toObject();
    t.format.width = std::clamp(f.value(QStringLiteral("width")).toInt(1920), 16, 16384);
    t.format.height = std::clamp(f.value(QStringLiteral("height")).toInt(1080), 16, 16384);
    t.format.fpsNum = std::max(1, f.value(QStringLiteral("fpsNum")).toInt(50));
    t.format.fpsDen = std::max(1, f.value(QStringLiteral("fpsDen")).toInt(1));
    t.format.interlaced = f.value(QStringLiteral("interlaced")).toBool(false);
    const QJsonObject s = o.value(QStringLiteral("signal")).toObject();
    t.signal.colorimetry = colorimetryFromId(s.value(QStringLiteral("colorimetry")).toString());
    t.signal.range = rangeFromId(s.value(QStringLiteral("range")).toString());
    const int bits = s.value(QStringLiteral("bitDepth")).toInt(10);
    t.signal.bits = (bits == 8 || bits == 10 || bits == 12 || bits == 16) ? bits : 10;
    const QJsonObject p = o.value(QStringLiteral("pattern")).toObject();
    t.patternId = p.value(QStringLiteral("type")).toString(t.patternId);
    t.patternProps = p.value(QStringLiteral("props")).toObject().toVariantMap();
    for (const QJsonValue &v : o.value(QStringLiteral("layers")).toArray())
        t.layers.push_back(LayerInstance::fromJson(v.toObject()));
    if (o.contains(QStringLiteral("brand")))
        t.brand = BrandKit::fromJson(o.value(QStringLiteral("brand")).toObject());
    t.fields = o.value(QStringLiteral("fields")).toObject().toVariantMap();
    return t;
}

bool CardTemplate::save(const QString &path, QString *error) const
{
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(toJson()).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error) *error = f.errorString();
        return false;
    }
    return true;
}

bool CardTemplate::load(const QString &path, CardTemplate *out, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (!doc.isObject()) {
        if (error) *error = pe.errorString();
        return false;
    }
    *out = fromJson(doc.object());
    return true;
}

static LayerInstance *findIn(QVector<LayerInstance> &list, const QString &uid)
{
    for (LayerInstance &l : list) {
        if (l.uid == uid)
            return &l;
        if (LayerInstance *c = findIn(l.children, uid))
            return c;
    }
    return nullptr;
}

LayerInstance *CardTemplate::findLayer(const QString &uid) { return findIn(layers, uid); }
const LayerInstance *CardTemplate::findLayer(const QString &uid) const
{
    return findIn(const_cast<QVector<LayerInstance> &>(layers), uid);
}

static bool removeIn(QVector<LayerInstance> &list, const QString &uid)
{
    for (int i = 0; i < list.size(); ++i) {
        if (list[i].uid == uid) {
            list.remove(i);
            return true;
        }
        if (removeIn(list[i].children, uid))
            return true;
    }
    return false;
}

bool CardTemplate::removeLayer(const QString &uid) { return removeIn(layers, uid); }

QStringList CardTemplate::standardFields()
{
    return {QStringLiteral("show"), QStringLiteral("venue"), QStringLiteral("client"), QStringLiteral("notes")};
}

QStringList CardTemplate::standardFieldLabels()
{
    return {QStringLiteral("Show / event"), QStringLiteral("Venue"), QStringLiteral("Client"), QStringLiteral("Notes")};
}

} // namespace bars
