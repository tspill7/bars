#pragma once

#include "cardtemplate.h"
#include "renderer.h"

#include <QDialog>
#include <QPointer>
#include <QRasterWindow>
#include <QTimer>

class QScreen;
class QTableWidget;
class QLabel;

// Shared animation clock so motion elements on every output stay in step.
double appClockSeconds();

// A fullscreen window on one display showing a card at the display's native pixels.
class OutputWindow : public QRasterWindow
{
    Q_OBJECT
public:
    OutputWindow(QScreen *screen, QWindow *parent = nullptr);
    void setCard(const bars::CardTemplate &card, quint64 revision);
    void setOutputName(const QString &name);
    void setRange(bars::Range r);
    QString screenName() const { return m_screenName; }

signals:
    void closeRequested();

protected:
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *) override;

private:
    void updateTimer();

    bars::Renderer m_renderer;
    bars::CardTemplate m_card;
    quint64 m_revision = 1;
    QString m_name;
    bars::Range m_range = bars::Range::Full;
    QString m_screenName;
    QTimer m_timer;
};

struct OutputConfig {
    QString screenName;
    bool enabled = false;
    QString source = QStringLiteral("editor"); // "editor", "preset:<n>", or a card file path
    QString outputName;
    bars::Range range = bars::Range::Full;
};

class OutputManager : public QObject
{
    Q_OBJECT
public:
    explicit OutputManager(QObject *parent = nullptr);
    ~OutputManager() override;
    void apply(const QVector<OutputConfig> &configs);
    void setEditorCard(const bars::CardTemplate &card, quint64 revision);
    void stopAll();
    int activeCount() const;
    QVector<OutputConfig> configs() const { return m_configs; }

signals:
    void activeChanged(int count);

private:
    bool cardFor(const OutputConfig &c, bars::CardTemplate *out) const;
    QVector<OutputConfig> m_configs;
    QHash<QString, QPointer<OutputWindow>> m_windows; // by screen name
    bars::CardTemplate m_editorCard;
    quint64 m_editorRevision = 0;
};

// Setup dialog: choose which displays go live, what each shows and how it's labelled.
class OutputsDialog : public QDialog
{
    Q_OBJECT
public:
    OutputsDialog(OutputManager *manager, QWidget *parent = nullptr);
    void refresh();

private:
    QVector<OutputConfig> collect() const;
    void identify();

    OutputManager *m_manager;
    QTableWidget *m_table = nullptr;
    QLabel *m_status = nullptr;
};
