#include "exporter.h"

#include "pattern.h"
#include "renderer.h"
#include "tiffwriter.h"

#include <algorithm>
#include <cmath>
#include <QDir>
#include <QFileInfo>
#include <QImageWriter>
#include <QRegularExpression>

namespace bars {

static QString sanitise(QString s)
{
    static const QRegularExpression bad(QStringLiteral("[^A-Za-z0-9 ._-]+"));
    s.replace(QChar(0x00D7), QLatin1Char('x'));
    s.replace(bad, QStringLiteral("-"));
    s = s.simplified();
    s.replace(QLatin1Char(' '), QLatin1Char('_'));
    return s.isEmpty() ? QStringLiteral("card") : s;
}

QString exportFileName(const CardTemplate &tpl, const ExportJob &job, QSize size)
{
    QString n = job.namePattern.isEmpty() ? QStringLiteral("{card}_{width}x{height}") : job.namePattern;
    n.replace(QLatin1String("{card}"), tpl.name);
    n.replace(QLatin1String("{template}"), tpl.name);
    n.replace(QLatin1String("{pattern}"), tpl.pattern()->name());
    n.replace(QLatin1String("{width}"), QString::number(size.width()));
    n.replace(QLatin1String("{height}"), QString::number(size.height()));
    n.replace(QLatin1String("{bits}"), QString::number(tpl.signal.bits));
    n.replace(QLatin1String("{range}"), rangeId(tpl.signal.range));
    n.replace(QLatin1String("{output}"), job.outputName);
    const QString ext = job.fileFormat == ExportJob::FileFormat::TIFF ? QStringLiteral(".tif") : QStringLiteral(".png");
    return sanitise(n) + ext;
}

bool writeImageFile(const QImage &img, const SignalFormat &fmt, const QString &path, ExportJob::FileFormat format,
                    QString *error)
{
    const QString desc = QStringLiteral("Bars test card. Signal: %1. Code values are %2.")
                             .arg(fmt.describe(),
                                  fmt.bits <= 8 ? QStringLiteral("stored directly")
                                                : QStringLiteral("MSB-aligned in 16-bit samples"));
    if (format == ExportJob::FileFormat::TIFF)
        return writeTiff(img, path, desc, error);

    QImage out = img.depth() == 64 ? img.convertToFormat(QImage::Format_RGBX64) : img.convertToFormat(QImage::Format_RGB888);
    out.setText(QStringLiteral("Software"), QStringLiteral("Bars"));
    out.setText(QStringLiteral("Description"), desc);
    out.setText(QStringLiteral("Bars-Colorimetry"), colorimetryName(fmt.colorimetry));
    out.setText(QStringLiteral("Bars-Range"), rangeName(fmt.range));
    out.setText(QStringLiteral("Bars-BitDepth"), QString::number(fmt.bits));
    QImageWriter w(path, "png");
    w.setCompression(1); // fast; still lossless
    if (!w.write(out)) {
        if (error) *error = w.errorString();
        return false;
    }
    return true;
}

ExportResult runExport(const CardTemplate &tpl, const ExportJob &job, const std::function<bool(int, int)> &progress)
{
    ExportResult r;
    QDir dir(job.folder);
    if (job.folder.isEmpty() || (!dir.exists() && !dir.mkpath(QStringLiteral(".")))) {
        r.error = QStringLiteral("Cannot use folder “%1”.").arg(job.folder);
        return r;
    }
    Renderer renderer;
    const QDateTime now = QDateTime::currentDateTime();
    const int total = int(job.sizes.size());
    for (int i = 0; i < total; ++i) {
        if (progress && !progress(i, total)) {
            r.error = QStringLiteral("Cancelled.");
            return r;
        }
        const QSize size = job.sizes[i];
        RenderTarget target{size, tpl.signal, job.outputName, false};
        const QImage img = renderer.render(tpl, target, job.time, now);
        const QString path = dir.filePath(exportFileName(tpl, job, size));
        if (!job.overwrite && QFileInfo::exists(path))
            continue;
        QString err;
        if (!writeImageFile(img, tpl.signal, path, job.fileFormat, &err)) {
            r.error = QStringLiteral("Could not write %1: %2").arg(QFileInfo(path).fileName(), err);
            return r;
        }
        r.files << path;
    }
    if (progress)
        progress(total, total);
    return r;
}

} // namespace bars
