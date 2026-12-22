#include "tokens.h"

#include "cardtemplate.h"
#include "pattern.h"

#include <algorithm>
#include <QRegularExpression>
#include <cmath>

namespace bars {

QVector<TokenInfo> availableTokens()
{
    return {
        {QStringLiteral("{show}"), QStringLiteral("Show / event name (card settings)")},
        {QStringLiteral("{venue}"), QStringLiteral("Venue (card settings)")},
        {QStringLiteral("{client}"), QStringLiteral("Client (card settings)")},
        {QStringLiteral("{notes}"), QStringLiteral("Notes (card settings)")},
        {QStringLiteral("{output}"), QStringLiteral("Output name, e.g. \"LED Wall L\" (set per live output)")},
        {QStringLiteral("{card}"), QStringLiteral("Card name")},
        {QStringLiteral("{pattern}"), QStringLiteral("Background pattern name")},
        {QStringLiteral("{brand}"), QStringLiteral("Brand kit name")},
        {QStringLiteral("{format}"), QStringLiteral("Video format, e.g. 1080p50")},
        {QStringLiteral("{resolution}"), QStringLiteral("Actual pixel size, e.g. 1920×1080")},
        {QStringLiteral("{framerate}"), QStringLiteral("Frame rate, e.g. 59.94")},
        {QStringLiteral("{colorimetry}"), QStringLiteral("BT.709 / BT.2020 / BT.601")},
        {QStringLiteral("{range}"), QStringLiteral("Narrow range / Full range")},
        {QStringLiteral("{bitdepth}"), QStringLiteral("e.g. 10-bit")},
        {QStringLiteral("{signal}"), QStringLiteral("Colorimetry · range · bit depth")},
        {QStringLiteral("{date}"), QStringLiteral("Date (YYYY-MM-DD)")},
        {QStringLiteral("{time}"), QStringLiteral("Clock, HH:MM:SS (animated)")},
        {QStringLiteral("{timecode}"), QStringLiteral("Time-of-day timecode with frames (animated)")},
    };
}

bool hasAnimatedTokens(const QString &text)
{
    return text.contains(QLatin1String("{time}")) || text.contains(QLatin1String("{timecode}"));
}

QString timeOfDayTimecode(const QDateTime &now, int fpsNum, int fpsDen)
{
    const QTime t = now.time();
    const double secs = t.msecsSinceStartOfDay() / 1000.0;
    const double fps = double(fpsNum) / double(fpsDen);
    const bool drop = fpsDen == 1001 && (fpsNum == 30000 || fpsNum == 60000);
    const int nominal = int(std::lround(fps));
    if (!drop) {
        const int whole = int(secs);
        const int frames = std::min(nominal - 1, int((secs - whole) * nominal));
        return QStringLiteral("%1:%2:%3:%4")
            .arg(whole / 3600, 2, 10, QLatin1Char('0'))
            .arg((whole / 60) % 60, 2, 10, QLatin1Char('0'))
            .arg(whole % 60, 2, 10, QLatin1Char('0'))
            .arg(frames, 2, 10, QLatin1Char('0'));
    }
    // Drop-frame: count real frames since midnight, then convert (SMPTE 12M algorithm).
    const qint64 frameCount = qint64(std::floor(secs * fps));
    const int dropFrames = nominal == 60 ? 4 : 2;
    const qint64 framesPer10Min = qint64(std::lround(fps * 600));
    const qint64 framesPerMin = qint64(nominal) * 60 - dropFrames;
    const qint64 d = frameCount / framesPer10Min;
    qint64 m = frameCount % framesPer10Min;
    qint64 adjusted = frameCount + qint64(dropFrames) * 9 * d;
    if (m > dropFrames)
        adjusted += qint64(dropFrames) * ((m - dropFrames) / framesPerMin);
    const int ff = int(adjusted % nominal);
    const int ss = int((adjusted / nominal) % 60);
    const int mm = int((adjusted / (nominal * 60)) % 60);
    const int hh = int((adjusted / (qint64(nominal) * 3600)) % 24);
    return QStringLiteral("%1:%2:%3;%4")
        .arg(hh, 2, 10, QLatin1Char('0'))
        .arg(mm, 2, 10, QLatin1Char('0'))
        .arg(ss, 2, 10, QLatin1Char('0'))
        .arg(ff, 2, 10, QLatin1Char('0'));
}

QString expandTokens(const QString &text, const TokenContext &ctx)
{
    if (!text.contains(QLatin1Char('{')))
        return text;
    static const QRegularExpression re(QStringLiteral("\\{([a-zA-Z0-9_]+)\\}"));
    QString out;
    out.reserve(text.size());
    int last = 0;
    auto it = re.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        out += text.mid(last, m.capturedStart() - last);
        last = m.capturedEnd();
        const QString key = m.captured(1).toLower();
        const CardTemplate *t = ctx.tpl;
        QString v;
        bool known = true;
        if (key == QLatin1String("output")) v = ctx.outputName.isEmpty() ? QStringLiteral("Output") : ctx.outputName;
        else if (key == QLatin1String("card") || key == QLatin1String("template")) v = t ? t->name : QString();
        else if (key == QLatin1String("pattern")) v = t ? t->pattern()->name() : QString();
        else if (key == QLatin1String("brand")) v = t ? t->brand.name : QString();
        else if (key == QLatin1String("format")) {
            if (t) {
                VideoFormat f = t->format;
                f.width = ctx.size.width();
                f.height = ctx.size.height();
                v = f.label();
            }
        }
        else if (key == QLatin1String("resolution")) v = QStringLiteral("%1×%2").arg(ctx.size.width()).arg(ctx.size.height());
        else if (key == QLatin1String("framerate")) v = t ? t->format.rateLabel() : QString();
        else if (key == QLatin1String("colorimetry")) v = colorimetryName(ctx.fmt.colorimetry);
        else if (key == QLatin1String("range")) v = rangeName(ctx.fmt.range);
        else if (key == QLatin1String("bitdepth")) v = QStringLiteral("%1-bit").arg(ctx.fmt.bits);
        else if (key == QLatin1String("signal")) v = ctx.fmt.describe();
        else if (key == QLatin1String("date")) v = ctx.now.date().toString(Qt::ISODate);
        else if (key == QLatin1String("time")) v = ctx.now.time().toString(QStringLiteral("HH:mm:ss"));
        else if (key == QLatin1String("timecode")) v = t ? timeOfDayTimecode(ctx.now, t->format.fpsNum, t->format.fpsDen) : QString();
        else if (t && t->fields.contains(key)) v = t->fields.value(key).toString();
        else if (CardTemplate::standardFields().contains(key)) v = QString();
        else known = false;
        out += known ? v : m.captured(0);
    }
    out += text.mid(last);
    return out;
}

} // namespace bars
