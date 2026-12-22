#pragma once

#include "cardtemplate.h"

#include <QSize>
#include <QStringList>
#include <functional>

namespace bars {

struct ExportJob {
    enum class FileFormat { PNG, TIFF };
    QVector<QSize> sizes;
    QString folder;
    QString namePattern = QStringLiteral("{card}_{width}x{height}");
    FileFormat fileFormat = FileFormat::PNG;
    double time = 0.0;          // animation time to capture for moving elements
    QString outputName;         // {output} token value
    bool overwrite = true;
};

struct ExportResult {
    QStringList files;
    QString error;
    bool ok() const { return error.isEmpty(); }
};

// Signal format of the card decides the file: 8-bit signals write 8-bit files; 10/12/16-bit
// signals write 16-bit files with the code values MSB-aligned (the usual convention).
ExportResult runExport(const CardTemplate &tpl, const ExportJob &job,
                       const std::function<bool(int done, int total)> &progress = {});
bool writeImageFile(const QImage &img, const SignalFormat &fmt, const QString &path, ExportJob::FileFormat format,
                    QString *error = nullptr);
QString exportFileName(const CardTemplate &tpl, const ExportJob &job, QSize size);

} // namespace bars
