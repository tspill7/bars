#include "dialogs.h"

#include "explain.h"
#include "exporter.h"
#include "imagecache.h"

#include <algorithm>
#include <cmath>
#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QUrl>
#include <QVBoxLayout>

using namespace bars;

static QLabel *hint(const QString &text)
{
    auto *l = new QLabel(text);
    l->setWordWrap(true);
    l->setObjectName(QStringLiteral("hint"));
    return l;
}

// ---------------------------------------------------------------- Card settings
CardSettingsDialog::CardSettingsDialog(const CardTemplate &card, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Card settings"));
    auto *v = new QVBoxLayout(this);
    auto *form = new QFormLayout;
    m_name = new QLineEdit(card.name);
    form->addRow(QStringLiteral("Card name:"), m_name);
    v->addLayout(form);

    auto *fmtBox = new QGroupBox(QStringLiteral("Video format"));
    auto *ff = new QFormLayout(fmtBox);
    m_sizePreset = new QComboBox;
    m_sizePreset->addItem(QStringLiteral("Custom"), QSize());
    for (const auto &p : VideoFormat::sizePresets())
        m_sizePreset->addItem(p.label, QSize(p.width, p.height));
    auto *wh = new QWidget;
    auto *whl = new QHBoxLayout(wh);
    whl->setContentsMargins(0, 0, 0, 0);
    m_w = new QSpinBox;
    m_h = new QSpinBox;
    m_w->setRange(16, 16384);
    m_h->setRange(16, 16384);
    m_w->setValue(card.format.width);
    m_h->setValue(card.format.height);
    whl->addWidget(m_w);
    whl->addWidget(new QLabel(QStringLiteral("×")));
    whl->addWidget(m_h);
    whl->addWidget(new QLabel(QStringLiteral("pixels")));
    whl->addStretch(1);
    ff->addRow(QStringLiteral("Size:"), m_sizePreset);
    ff->addRow(QString(), wh);
    auto syncPreset = [this] {
        QSignalBlocker b(m_sizePreset);
        const int i = m_sizePreset->findData(QSize(m_w->value(), m_h->value()));
        m_sizePreset->setCurrentIndex(std::max(0, i));
    };
    syncPreset();
    connect(m_sizePreset, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        const QSize s = m_sizePreset->currentData().toSize();
        if (s.isValid()) {
            m_w->setValue(s.width());
            m_h->setValue(s.height());
        }
    });
    connect(m_w, qOverload<int>(&QSpinBox::valueChanged), this, syncPreset);
    connect(m_h, qOverload<int>(&QSpinBox::valueChanged), this, syncPreset);
    m_rate = new QComboBox;
    for (const auto &r : VideoFormat::rates())
        m_rate->addItem(r.label, QStringLiteral("%1/%2").arg(r.num).arg(r.den));
    m_rate->setCurrentIndex(std::max(0, m_rate->findData(QStringLiteral("%1/%2").arg(card.format.fpsNum).arg(card.format.fpsDen))));
    ff->addRow(QStringLiteral("Frame rate:"), m_rate);
    m_interlaced = new QCheckBox(QStringLiteral("Interlaced (label only, e.g. 1080i50)"));
    m_interlaced->setChecked(card.format.interlaced);
    ff->addRow(QString(), m_interlaced);
    v->addWidget(fmtBox);

    auto *sigBox = new QGroupBox(QStringLiteral("Signal"));
    auto *sf = new QFormLayout(sigBox);
    m_colorimetry = new QComboBox;
    m_colorimetry->addItem(QStringLiteral("BT.709 (HD)"), colorimetryId(Colorimetry::BT709));
    m_colorimetry->addItem(QStringLiteral("BT.2020 (UHD / wide colour)"), colorimetryId(Colorimetry::BT2020));
    m_colorimetry->addItem(QStringLiteral("BT.601 (SD)"), colorimetryId(Colorimetry::BT601));
    m_colorimetry->setCurrentIndex(std::max(0, m_colorimetry->findData(colorimetryId(card.signal.colorimetry))));
    sf->addRow(QStringLiteral("Colorimetry:"), m_colorimetry);
    m_range = new QComboBox;
    m_range->addItem(QStringLiteral("Narrow (video / legal: black 64, white 940 in 10-bit)"), rangeId(Range::Narrow));
    m_range->addItem(QStringLiteral("Full (PC: every code value used)"), rangeId(Range::Full));
    m_range->setCurrentIndex(card.signal.range == Range::Full ? 1 : 0);
    sf->addRow(QStringLiteral("Range:"), m_range);
    m_bits = new QComboBox;
    for (int b : {8, 10, 12, 16})
        m_bits->addItem(QStringLiteral("%1-bit").arg(b), b);
    m_bits->setCurrentIndex(std::max(0, m_bits->findData(card.signal.bits)));
    sf->addRow(QStringLiteral("Bit depth:"), m_bits);
    sf->addRow(hint(QStringLiteral(
        "These decide the exact code values Bars produces in exports and in the code-value readout. Broadcast "
        "pipelines normally use narrow range. Exported files at 10/12/16-bit are written as 16-bit PNG/TIFF with "
        "the code values MSB-aligned. Live outputs choose their own range per display.")));
    v->addWidget(sigBox);

    auto *fieldBox = new QGroupBox(QStringLiteral("Text fields (for {tokens})"));
    auto *fl = new QFormLayout(fieldBox);
    const QStringList keys = CardTemplate::standardFields();
    const QStringList labels = CardTemplate::standardFieldLabels();
    for (int i = 0; i < keys.size(); ++i) {
        auto *e = new QLineEdit(card.fields.value(keys[i]).toString());
        e->setPlaceholderText(QStringLiteral("{%1}").arg(keys[i]));
        fl->addRow(labels[i] + QLatin1Char(':'), e);
        m_fields << e;
    }
    m_custom = new QPlainTextEdit;
    m_custom->setPlaceholderText(QStringLiteral("One per line, e.g.\ndirector = Sam Lee\nchannel = 7"));
    m_custom->setFixedHeight(64);
    QStringList customLines;
    for (auto it = card.fields.begin(); it != card.fields.end(); ++it)
        if (!keys.contains(it.key()))
            customLines << QStringLiteral("%1 = %2").arg(it.key(), it.value().toString());
    m_custom->setPlainText(customLines.join(QLatin1Char('\n')));
    fl->addRow(QStringLiteral("Custom fields:"), m_custom);
    v->addWidget(fieldBox);

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(bb);
}

void CardSettingsDialog::applyTo(CardTemplate &card) const
{
    card.name = m_name->text().trimmed().isEmpty() ? card.name : m_name->text().trimmed();
    card.format.width = m_w->value();
    card.format.height = m_h->value();
    const QStringList rate = m_rate->currentData().toString().split(QLatin1Char('/'));
    card.format.fpsNum = rate.value(0).toInt();
    card.format.fpsDen = std::max(1, rate.value(1).toInt());
    card.format.interlaced = m_interlaced->isChecked();
    card.signal.colorimetry = colorimetryFromId(m_colorimetry->currentData().toString());
    card.signal.range = rangeFromId(m_range->currentData().toString());
    card.signal.bits = m_bits->currentData().toInt();
    const QStringList keys = CardTemplate::standardFields();
    QVariantMap fields;
    for (int i = 0; i < keys.size(); ++i)
        fields[keys[i]] = m_fields[i]->text();
    static const QRegularExpression keyRe(QStringLiteral("^[A-Za-z0-9_]+$"));
    for (const QString &line : m_custom->toPlainText().split(QLatin1Char('\n'))) {
        const int eq = line.indexOf(QLatin1Char('='));
        if (eq <= 0)
            continue;
        const QString k = line.left(eq).trimmed().toLower();
        if (keyRe.match(k).hasMatch())
            fields[k] = line.mid(eq + 1).trimmed();
    }
    card.fields = fields;
}

// ---------------------------------------------------------------- Brand kit
QString BrandKitDialog::brandsDir()
{
    const QString d = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/brands");
    QDir().mkpath(d);
    return d;
}

static QPixmap logoPixmap(const QString &src, QSize box)
{
    QPixmap pm(box);
    pm.fill(QColor(0x15, 0x18, 0x1d));
    if (src.isEmpty())
        return pm;
    ImageCache cache;
    const double aspect = cache.aspect(src);
    int h = box.height() - 8;
    int w = int(h * aspect);
    if (w > box.width() - 8) {
        w = box.width() - 8;
        h = int(w / aspect);
    }
    const QImage img = cache.get(src, h, SignalFormat{Colorimetry::BT709, Range::Full, 8});
    QPainter p(&pm);
    if (!img.isNull())
        p.drawImage(QRect((box.width() - w) / 2, (box.height() - h) / 2, w, h), img);
    return pm;
}

BrandKitDialog::BrandKitDialog(const BrandKit &kit, QWidget *parent)
    : QDialog(parent)
    , m_kit(kit)
{
    setWindowTitle(QStringLiteral("Brand kit"));
    auto *v = new QVBoxLayout(this);
    v->addWidget(hint(QStringLiteral(
        "Layers that use “Brand” colours, the brand font or the brand logo update automatically when you change the kit. "
        "Save kits to reuse them, or export a kit file to share with other operators.")));

    auto *libRow = new QHBoxLayout;
    m_library = new QComboBox;
    auto *loadBtn = new QPushButton(QStringLiteral("Load"));
    auto *saveBtn = new QPushButton(QStringLiteral("Save to library"));
    libRow->addWidget(new QLabel(QStringLiteral("Library:")));
    libRow->addWidget(m_library, 1);
    libRow->addWidget(loadBtn);
    libRow->addWidget(saveBtn);
    v->addLayout(libRow);

    auto *form = new QFormLayout;
    m_name = new QLineEdit;
    form->addRow(QStringLiteral("Kit name:"), m_name);
    const QStringList slotIds = BrandKit::colorSlots();
    const QStringList labels = BrandKit::colorSlotLabels();
    for (int i = 0; i < slotIds.size(); ++i) {
        auto *b = new QPushButton;
        b->setMinimumWidth(140);
        const QString slot = slotIds[i];
        connect(b, &QPushButton::clicked, this, [this, slot] {
            const QColor c = QColorDialog::getColor(m_kit.color(slot), this, QStringLiteral("Brand colour"));
            if (c.isValid()) {
                m_kit.setColor(slot, c);
                load(m_kit);
            }
        });
        m_colourButtons.insert(slot, b);
        form->addRow(labels[i] + QLatin1Char(':'), b);
    }
    m_font = new QComboBox;
    m_font->addItem(QStringLiteral("System default"), QString());
    for (const QString &f : QFontDatabase::families())
        m_font->addItem(f, f);
    m_font->setMaxVisibleItems(20);
    form->addRow(QStringLiteral("Font:"), m_font);
    connect(m_font, qOverload<int>(&QComboBox::currentIndexChanged), this,
            [this](int) { m_kit.font = m_font->currentData().toString(); });

    auto logoRow = [this, form](const QString &label, QLabel *&preview, bool alt) {
        auto *w = new QWidget;
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        preview = new QLabel;
        preview->setFixedSize(160, 72);
        auto *choose = new QPushButton(QStringLiteral("Choose…"));
        auto *clear = new QPushButton(alt ? QStringLiteral("Clear") : QStringLiteral("Use Bars logo"));
        h->addWidget(preview);
        h->addWidget(choose);
        h->addWidget(clear);
        h->addStretch(1);
        form->addRow(label, w);
        connect(choose, &QPushButton::clicked, this, [this, alt] {
            const QString uri = pickLogo();
            if (uri.isEmpty())
                return;
            (alt ? m_kit.logoAlt : m_kit.logo) = uri;
            refreshLogos();
        });
        connect(clear, &QPushButton::clicked, this, [this, alt] {
            (alt ? m_kit.logoAlt : m_kit.logo) = alt ? QString() : QStringLiteral("builtin:bars");
            refreshLogos();
        });
    };
    logoRow(QStringLiteral("Logo:"), m_logo, false);
    logoRow(QStringLiteral("Alternate logo:"), m_logoAlt, true);
    v->addLayout(form);

    auto *fileRow = new QHBoxLayout;
    auto *importBtn = new QPushButton(QStringLiteral("Import kit file…"));
    auto *exportBtn = new QPushButton(QStringLiteral("Export kit file…"));
    fileRow->addWidget(importBtn);
    fileRow->addWidget(exportBtn);
    fileRow->addStretch(1);
    v->addLayout(fileRow);

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    bb->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Apply to card"));
    connect(bb, &QDialogButtonBox::accepted, this, [this] {
        m_kit.name = m_name->text().trimmed().isEmpty() ? QStringLiteral("Untitled kit") : m_name->text().trimmed();
        accept();
    });
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(bb);

    auto readKit = [this](const QString &path, BrandKit *out) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            return false;
        const QJsonDocument d = QJsonDocument::fromJson(f.readAll());
        if (!d.isObject())
            return false;
        *out = BrandKit::fromJson(d.object());
        return true;
    };
    auto writeKit = [this](const QString &path) {
        m_kit.name = m_name->text().trimmed();
        QSaveFile f(path);
        if (!f.open(QIODevice::WriteOnly))
            return false;
        f.write(QJsonDocument(m_kit.toJson()).toJson());
        return f.commit();
    };
    connect(loadBtn, &QPushButton::clicked, this, [this, readKit] {
        BrandKit k;
        if (readKit(m_library->currentData().toString(), &k)) {
            m_kit = k;
            load(m_kit);
        }
    });
    connect(saveBtn, &QPushButton::clicked, this, [this, writeKit] {
        QString base = m_name->text().trimmed();
        base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9 ._-]+")), QStringLiteral("-"));
        if (base.isEmpty()) {
            QMessageBox::information(this, QStringLiteral("Brand kit"), QStringLiteral("Give the kit a name first."));
            return;
        }
        if (!writeKit(QDir(brandsDir()).filePath(base + QStringLiteral(".barsbrand"))))
            QMessageBox::warning(this, QStringLiteral("Brand kit"), QStringLiteral("Could not save the kit."));
        refreshLibrary();
        m_library->setCurrentIndex(std::max(0, m_library->findText(base)));
    });
    connect(importBtn, &QPushButton::clicked, this, [this, readKit] {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Import brand kit"), QString(),
                                                          QStringLiteral("Bars brand kit (*.barsbrand)"));
        BrandKit k;
        if (!path.isEmpty() && readKit(path, &k)) {
            m_kit = k;
            load(m_kit);
        }
    });
    connect(exportBtn, &QPushButton::clicked, this, [this, writeKit] {
        const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export brand kit"),
                                                          m_name->text() + QStringLiteral(".barsbrand"),
                                                          QStringLiteral("Bars brand kit (*.barsbrand)"));
        if (!path.isEmpty() && !writeKit(path))
            QMessageBox::warning(this, QStringLiteral("Brand kit"), QStringLiteral("Could not write the file."));
    });

    refreshLibrary();
    load(m_kit);
}

void BrandKitDialog::refreshLibrary()
{
    m_library->clear();
    QDir d(brandsDir());
    for (const QFileInfo &fi : d.entryInfoList({QStringLiteral("*.barsbrand")}, QDir::Files, QDir::Name | QDir::IgnoreCase))
        m_library->addItem(fi.completeBaseName(), fi.absoluteFilePath());
    if (m_library->count() == 0)
        m_library->addItem(QStringLiteral("(no saved kits)"), QString());
}

void BrandKitDialog::load(const BrandKit &k)
{
    m_name->setText(k.name);
    for (auto it = m_colourButtons.begin(); it != m_colourButtons.end(); ++it) {
        const QColor c = k.color(it.key());
        QPixmap pm(18, 18);
        pm.fill(c);
        it.value()->setIcon(QIcon(pm));
        it.value()->setText(c.name().toUpper());
    }
    {
        QSignalBlocker b(m_font);
        m_font->setCurrentIndex(std::max(0, m_font->findData(k.font)));
    }
    refreshLogos();
}

void BrandKitDialog::refreshLogos()
{
    m_logo->setPixmap(logoPixmap(m_kit.logo, m_logo->size()));
    m_logoAlt->setPixmap(logoPixmap(m_kit.logoAlt, m_logoAlt->size()));
}

QString BrandKitDialog::pickLogo()
{
    QSettings s;
    const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("Choose logo"),
                                                      s.value(QStringLiteral("lastImageDir")).toString(),
                                                      QStringLiteral("Images (*.png *.svg *.jpg *.jpeg *.webp)"));
    if (file.isEmpty())
        return {};
    s.setValue(QStringLiteral("lastImageDir"), QFileInfo(file).absolutePath());
    QString err;
    const QString uri = ImageCache::toDataUri(file, &err);
    if (uri.isEmpty())
        QMessageBox::warning(this, QStringLiteral("Logo"), err);
    return uri;
}

// ---------------------------------------------------------------- Export
ExportDialog::ExportDialog(const CardTemplate &card, double animTime, QWidget *parent)
    : QDialog(parent)
    , m_card(card)
{
    setWindowTitle(QStringLiteral("Export stills"));
    resize(560, 640);
    QSettings settings;
    auto *v = new QVBoxLayout(this);
    auto *form = new QFormLayout;
    m_format = new QComboBox;
    m_format->addItem(QStringLiteral("PNG (lossless, 8 or 16-bit)"), QStringLiteral("png"));
    m_format->addItem(QStringLiteral("TIFF (uncompressed, 8 or 16-bit)"), QStringLiteral("tiff"));
    m_format->setCurrentIndex(settings.value(QStringLiteral("export/format")).toString() == QLatin1String("tiff") ? 1 : 0);
    form->addRow(QStringLiteral("File type:"), m_format);
    v->addLayout(form);

    auto *sizeBox = new QGroupBox(QStringLiteral("Resolutions"));
    auto *sv = new QVBoxLayout(sizeBox);
    m_sizes = new QListWidget;
    auto addSize = [this](const QString &label, QSize s, bool checked) {
        auto *it = new QListWidgetItem(label, m_sizes);
        it->setData(Qt::UserRole, s);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        it->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
    };
    addSize(QStringLiteral("Card size (%1×%2)").arg(card.format.width).arg(card.format.height), card.format.size(), true);
    for (const auto &p : VideoFormat::sizePresets())
        if (QSize(p.width, p.height) != card.format.size())
            addSize(p.label, QSize(p.width, p.height), false);
    m_sizes->setMaximumHeight(200);
    sv->addWidget(m_sizes);
    m_customSizes = new QLineEdit(settings.value(QStringLiteral("export/custom")).toString());
    m_customSizes->setPlaceholderText(QStringLiteral("Extra sizes, e.g. 3840x1080, 1536x768 (LED walls)"));
    sv->addWidget(m_customSizes);
    v->addWidget(sizeBox);

    auto *sigBox = new QGroupBox(QStringLiteral("Signal"));
    auto *sf = new QFormLayout(sigBox);
    m_range = new QComboBox;
    m_range->addItem(QStringLiteral("Narrow (video levels)"), rangeId(Range::Narrow));
    m_range->addItem(QStringLiteral("Full (PC levels)"), rangeId(Range::Full));
    m_range->setCurrentIndex(card.signal.range == Range::Full ? 1 : 0);
    sf->addRow(QStringLiteral("Range:"), m_range);
    m_bits = new QComboBox;
    m_bits->addItem(QStringLiteral("8-bit (8-bit file)"), 8);
    m_bits->addItem(QStringLiteral("10-bit (16-bit file)"), 10);
    m_bits->addItem(QStringLiteral("12-bit (16-bit file)"), 12);
    m_bits->addItem(QStringLiteral("16-bit (16-bit file)"), 16);
    m_bits->setCurrentIndex(std::max(0, m_bits->findData(card.signal.bits)));
    sf->addRow(QStringLiteral("Bit depth:"), m_bits);
    sf->addRow(hint(QStringLiteral("Image files are usually read as full range. Choose narrow range when the file "
                                   "feeds a broadcast system that treats stills as video levels (e.g. a playout server).")));
    v->addWidget(sigBox);

    auto *optBox = new QGroupBox(QStringLiteral("Content"));
    auto *of = new QFormLayout(optBox);
    m_time = new QDoubleSpinBox;
    m_time->setRange(0, 3600);
    m_time->setDecimals(2);
    m_time->setSuffix(QStringLiteral(" s"));
    m_time->setValue(animTime);
    of->addRow(QStringLiteral("Moving elements at:"), m_time);
    m_outputName = new QLineEdit(settings.value(QStringLiteral("export/output"), QStringLiteral("Output 1")).toString());
    of->addRow(QStringLiteral("{output} name:"), m_outputName);
    v->addWidget(optBox);

    auto *fileBox = new QGroupBox(QStringLiteral("Destination"));
    auto *fl = new QFormLayout(fileBox);
    auto *folderRow = new QWidget;
    auto *fr = new QHBoxLayout(folderRow);
    fr->setContentsMargins(0, 0, 0, 0);
    m_folder = new QLineEdit(settings.value(QStringLiteral("export/folder"),
                                            QStandardPaths::writableLocation(QStandardPaths::PicturesLocation))
                                 .toString());
    auto *browse = new QPushButton(QStringLiteral("Browse…"));
    fr->addWidget(m_folder, 1);
    fr->addWidget(browse);
    fl->addRow(QStringLiteral("Folder:"), folderRow);
    m_pattern = new QLineEdit(settings.value(QStringLiteral("export/pattern"), QStringLiteral("{card}_{width}x{height}")).toString());
    m_pattern->setToolTip(QStringLiteral("Tokens: {card} {pattern} {width} {height} {bits} {range} {output}"));
    fl->addRow(QStringLiteral("File names:"), m_pattern);
    v->addWidget(fileBox);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString d = QFileDialog::getExistingDirectory(this, QStringLiteral("Export folder"), m_folder->text());
        if (!d.isEmpty())
            m_folder->setText(d);
    });

    m_summary = new QLabel;
    m_summary->setObjectName(QStringLiteral("hint"));
    v->addWidget(m_summary);
    auto updateSummary = [this] {
        QString err;
        const int n = int(chosenSizes(&err).size());
        m_summary->setText(err.isEmpty() ? QStringLiteral("%1 file(s) will be written.").arg(n) : err);
    };
    connect(m_sizes, &QListWidget::itemChanged, this, updateSummary);
    connect(m_customSizes, &QLineEdit::textChanged, this, updateSummary);
    updateSummary();

    auto *bb = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto *go = bb->addButton(QStringLiteral("Export"), QDialogButtonBox::AcceptRole);
    go->setDefault(true);
    connect(bb, &QDialogButtonBox::accepted, this, &ExportDialog::runExport);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(bb);
}

QVector<QSize> ExportDialog::chosenSizes(QString *error) const
{
    QVector<QSize> out;
    for (int i = 0; i < m_sizes->count(); ++i)
        if (m_sizes->item(i)->checkState() == Qt::Checked)
            out << m_sizes->item(i)->data(Qt::UserRole).toSize();
    static const QRegularExpression re(QStringLiteral("^\\s*(\\d+)\\s*[xX×]\\s*(\\d+)\\s*$"));
    for (const QString &part : m_customSizes->text().split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const auto m = re.match(part);
        if (!m.hasMatch()) {
            if (error) *error = QStringLiteral("Couldn't read size “%1”. Use WIDTHxHEIGHT.").arg(part.trimmed());
            continue;
        }
        const QSize s(m.captured(1).toInt(), m.captured(2).toInt());
        if (s.width() < 16 || s.height() < 16 || s.width() > 16384 || s.height() > 16384) {
            if (error) *error = QStringLiteral("Size “%1” is out of range (16–16384).").arg(part.trimmed());
            continue;
        }
        if (!out.contains(s))
            out << s;
    }
    if (out.isEmpty() && error && error->isEmpty())
        *error = QStringLiteral("Choose at least one resolution.");
    return out;
}

void ExportDialog::runExport()
{
    QString err;
    const QVector<QSize> sizes = chosenSizes(&err);
    if (!err.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Export"), err);
        return;
    }
    CardTemplate card = m_card;
    card.signal.range = rangeFromId(m_range->currentData().toString());
    card.signal.bits = m_bits->currentData().toInt();
    ExportJob job;
    job.sizes = sizes;
    job.folder = m_folder->text();
    job.namePattern = m_pattern->text();
    job.fileFormat = m_format->currentData().toString() == QLatin1String("tiff") ? ExportJob::FileFormat::TIFF
                                                                                 : ExportJob::FileFormat::PNG;
    job.time = m_time->value();
    job.outputName = m_outputName->text();

    // Warn before overwriting.
    QStringList existing;
    for (const QSize &s : sizes) {
        const QString path = QDir(job.folder).filePath(exportFileName(card, job, s));
        if (QFileInfo::exists(path))
            existing << QFileInfo(path).fileName();
    }
    if (!existing.isEmpty() &&
        QMessageBox::question(this, QStringLiteral("Replace files?"),
                              QStringLiteral("%1 file(s) already exist and will be replaced:\n%2")
                                  .arg(existing.size())
                                  .arg(existing.mid(0, 6).join(QLatin1Char('\n')))) != QMessageBox::Yes)
        return;

    QSettings s;
    s.setValue(QStringLiteral("export/format"), m_format->currentData());
    s.setValue(QStringLiteral("export/custom"), m_customSizes->text());
    s.setValue(QStringLiteral("export/folder"), job.folder);
    s.setValue(QStringLiteral("export/pattern"), job.namePattern);
    s.setValue(QStringLiteral("export/output"), job.outputName);

    QProgressDialog progress(QStringLiteral("Exporting…"), QStringLiteral("Cancel"), 0, int(sizes.size()), this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    const ExportResult r = bars::runExport(card, job, [&](int done, int total) {
        progress.setMaximum(total);
        progress.setValue(done);
        QApplication::processEvents();
        return !progress.wasCanceled();
    });
    progress.close();
    if (!r.ok()) {
        QMessageBox::warning(this, QStringLiteral("Export"), r.error);
        return;
    }
    QMessageBox box(QMessageBox::Information, QStringLiteral("Export finished"),
                    QStringLiteral("%1 file(s) written to %2.").arg(r.files.size()).arg(QDir::toNativeSeparators(job.folder)),
                    QMessageBox::Ok, this);
    QPushButton *show = box.addButton(QStringLiteral("Open folder"), QMessageBox::ActionRole);
    box.exec();
    if (box.clickedButton() == show)
        QDesktopServices::openUrl(QUrl::fromLocalFile(job.folder));
    accept();
}

// ---------------------------------------------------------------- Glossary
GlossaryDialog::GlossaryDialog(int skill, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Glossary"));
    resize(760, 520);
    auto *v = new QVBoxLayout(this);
    auto *search = new QLineEdit;
    search->setPlaceholderText(QStringLiteral("Search terms…"));
    search->setClearButtonEnabled(true);
    v->addWidget(search);
    auto *h = new QHBoxLayout;
    auto *list = new QListWidget;
    list->setMaximumWidth(240);
    auto *text = new QTextBrowser;
    h->addWidget(list);
    h->addWidget(text, 1);
    v->addLayout(h, 1);
    const auto &entries = ExplainLibrary::instance().glossary();
    for (int i = 0; i < entries.size(); ++i) {
        auto *it = new QListWidgetItem(entries[i].title, list);
        it->setData(Qt::UserRole, i);
    }
    list->sortItems();
    connect(list, &QListWidget::currentItemChanged, this, [=](QListWidgetItem *it) {
        if (it)
            text->setHtml(ExplainLibrary::toHtml(entries[it->data(Qt::UserRole).toInt()], skill));
    });
    connect(search, &QLineEdit::textChanged, this, [=](const QString &q) {
        for (int i = 0; i < list->count(); ++i) {
            const ExplainEntry &e = entries[list->item(i)->data(Qt::UserRole).toInt()];
            const bool match = q.isEmpty() || e.title.contains(q, Qt::CaseInsensitive) || e.basic.contains(q, Qt::CaseInsensitive);
            list->item(i)->setHidden(!match);
        }
    });
    if (list->count())
        list->setCurrentRow(0);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(bb);
}
