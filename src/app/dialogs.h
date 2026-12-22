#pragma once

#include "cardtemplate.h"

#include <QDialog>

class QComboBox;
class QLineEdit;
class QSpinBox;
class QCheckBox;
class QPushButton;
class QLabel;
class QListWidget;
class QDoubleSpinBox;
class QPlainTextEdit;

// Card name, video format, signal settings and the text fields used by tokens.
class CardSettingsDialog : public QDialog
{
    Q_OBJECT
public:
    CardSettingsDialog(const bars::CardTemplate &card, QWidget *parent = nullptr);
    void applyTo(bars::CardTemplate &card) const;

private:
    QLineEdit *m_name;
    QComboBox *m_sizePreset;
    QSpinBox *m_w;
    QSpinBox *m_h;
    QComboBox *m_rate;
    QCheckBox *m_interlaced;
    QComboBox *m_colorimetry;
    QComboBox *m_range;
    QComboBox *m_bits;
    QVector<QLineEdit *> m_fields;
    QPlainTextEdit *m_custom;
};

// Brand kit: colours, font and logos. Kits can be saved to a library and shared as files.
class BrandKitDialog : public QDialog
{
    Q_OBJECT
public:
    BrandKitDialog(const bars::BrandKit &kit, QWidget *parent = nullptr);
    bars::BrandKit kit() const { return m_kit; }
    static QString brandsDir();

private:
    void load(const bars::BrandKit &k);
    void refreshLogos();
    void refreshLibrary();
    QString pickLogo();

    bars::BrandKit m_kit;
    QLineEdit *m_name;
    QHash<QString, QPushButton *> m_colourButtons;
    QComboBox *m_font;
    QLabel *m_logo;
    QLabel *m_logoAlt;
    QComboBox *m_library;
};

// Export stills at one or many resolutions.
class ExportDialog : public QDialog
{
    Q_OBJECT
public:
    ExportDialog(const bars::CardTemplate &card, double animTime, QWidget *parent = nullptr);

private:
    void runExport();
    QVector<QSize> chosenSizes(QString *error) const;

    bars::CardTemplate m_card;
    QComboBox *m_format;
    QListWidget *m_sizes;
    QLineEdit *m_customSizes;
    QComboBox *m_range;
    QComboBox *m_bits;
    QDoubleSpinBox *m_time;
    QLineEdit *m_outputName;
    QLineEdit *m_folder;
    QLineEdit *m_pattern;
    QLabel *m_summary;
};

// Searchable glossary of broadcast terms.
class GlossaryDialog : public QDialog
{
    Q_OBJECT
public:
    GlossaryDialog(int skill, QWidget *parent = nullptr);
};
