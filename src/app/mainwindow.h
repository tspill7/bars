#pragma once

#include "cardtemplate.h"
#include "protection.h"

#include <QElapsedTimer>
#include <QJsonObject>
#include <QMainWindow>
#include <QPointer>
#include <functional>

class PreviewWidget;
class LayersPanel;
class LibraryPanel;
class PropertyEditor;
class OutputManager;
class OutputsDialog;
class QTextBrowser;
class QLabel;
class QComboBox;
class QAction;
class QToolButton;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    bool openFile(const QString &path);
    void loadCard(const bars::CardTemplate &card, const QString &path = QString());
    void setExplainMode(bool on);
    void showExplain(const QString &key, const QString &subtitle = QString());
    void selectLayer(const QString &uid);
    bool selectLayerNamed(const QString &name);
    void showOutputsDialog();

protected:
    void closeEvent(QCloseEvent *e) override;

private:
    void buildUi();
    void buildActions();
    void modify(const std::function<void(bars::CardTemplate &)> &fn, const QString &mergeKey = QString(),
                bool rebuildInspector = true);
    void cardChanged(bool rebuildInspector);
    void rebuildInspector();
    void updateTitle();
    void updateWarnings();
    void undo();
    void redo();
    bool save(bool saveAs);
    bool confirmDiscard();
    int skill() const;
    void addLayer(const QString &type, const QVariantMap &props, const QString &name, bool inside);

    bars::CardTemplate m_card;
    quint64 m_revision = 1;
    QString m_path;
    bool m_dirty = false;
    QString m_selected; // layer uid, "" = background pattern
    QString m_explainKey;
    QString m_explainSubtitle;
    QVector<bars::ProtectionWarning> m_warnings;

    QVector<QJsonObject> m_undo;
    QVector<QJsonObject> m_redo;
    QString m_lastMergeKey;
    QElapsedTimer m_mergeTimer;

    PreviewWidget *m_preview = nullptr;
    LayersPanel *m_layers = nullptr;
    LibraryPanel *m_library = nullptr;
    PropertyEditor *m_props = nullptr;
    QTextBrowser *m_explain = nullptr;
    QLabel *m_warningBar = nullptr;
    QLabel *m_readout = nullptr;
    QLabel *m_signalLabel = nullptr;
    QComboBox *m_skill = nullptr;
    OutputManager *m_outputs = nullptr;
    QPointer<OutputsDialog> m_outputsDialog;

    QAction *m_undoAct = nullptr;
    QAction *m_redoAct = nullptr;
    QAction *m_explainAct = nullptr;
    QAction *m_playAct = nullptr;
    QAction *m_fitAct = nullptr;
    QAction *m_expandAct = nullptr;
    QToolButton *m_liveButton = nullptr;
};
