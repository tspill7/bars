#include "mainwindow.h"

#include "dialogs.h"
#include "explain.h"
#include "layerspanel.h"
#include "librarypanel.h"
#include "outputs.h"
#include "pattern.h"
#include "presets.h"
#include "previewwidget.h"
#include "propertyeditor.h"

#include <algorithm>
#include <cmath>
#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QScrollArea>
#include <QSettings>
#include <QStatusBar>
#include <QTextBrowser>
#include <QToolBar>
#include <QToolButton>
#include <QTimer>
#include <QDir>
#include <QVBoxLayout>

using namespace bars;

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    m_outputs = new OutputManager(this);
    m_card = defaultCard();
    buildUi();
    buildActions();
    QSettings s;
    restoreGeometry(s.value(QStringLiteral("window/geometry")).toByteArray());
    restoreState(s.value(QStringLiteral("window/state")).toByteArray());
    m_mergeTimer.start();
    cardChanged(true);
    showExplain(m_card.pattern()->explainKey(), m_card.pattern()->name());
    m_dirty = false;
    updateTitle();
}

MainWindow::~MainWindow() = default;

int MainWindow::skill() const { return m_skill ? m_skill->currentData().toInt() : 0; }

void MainWindow::buildUi()
{
    setWindowIcon(QIcon(QStringLiteral(":/bars/appicon.svg")));
    setDockOptions(QMainWindow::AnimatedDocks | QMainWindow::AllowTabbedDocks);
    resize(1500, 920);

    // Centre: preview + warning bar
    auto *centre = new QWidget;
    auto *cv = new QVBoxLayout(centre);
    cv->setContentsMargins(0, 0, 0, 0);
    cv->setSpacing(0);
    m_preview = new PreviewWidget;
    cv->addWidget(m_preview, 1);
    m_warningBar = new QLabel;
    m_warningBar->setObjectName(QStringLiteral("warningBar"));
    m_warningBar->setWordWrap(true);
    m_warningBar->hide();
    cv->addWidget(m_warningBar);
    setCentralWidget(centre);

    // Left: library + layers
    m_library = new LibraryPanel;
    auto *libDock = new QDockWidget(QStringLiteral("Library"), this);
    libDock->setObjectName(QStringLiteral("libraryDock"));
    libDock->setWidget(m_library);
    libDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    addDockWidget(Qt::LeftDockWidgetArea, libDock);

    m_layers = new LayersPanel;
    auto *layerDock = new QDockWidget(QStringLiteral("Layers"), this);
    layerDock->setObjectName(QStringLiteral("layersDock"));
    layerDock->setWidget(m_layers);
    layerDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    addDockWidget(Qt::LeftDockWidgetArea, layerDock);
    resizeDocks({libDock, layerDock}, {270, 270}, Qt::Horizontal);
    resizeDocks({libDock, layerDock}, {430, 430}, Qt::Vertical);

    // Right: properties + explain
    m_props = new PropertyEditor;
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setWidget(m_props);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *propDock = new QDockWidget(QStringLiteral("Properties"), this);
    propDock->setObjectName(QStringLiteral("propertiesDock"));
    propDock->setWidget(scroll);
    propDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    addDockWidget(Qt::RightDockWidgetArea, propDock);

    m_explain = new QTextBrowser;
    m_explain->setOpenExternalLinks(true);
    auto *explainDock = new QDockWidget(QStringLiteral("Explain"), this);
    explainDock->setObjectName(QStringLiteral("explainDock"));
    explainDock->setWidget(m_explain);
    explainDock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    addDockWidget(Qt::RightDockWidgetArea, explainDock);
    resizeDocks({propDock, explainDock}, {360, 360}, Qt::Horizontal);
    resizeDocks({propDock, explainDock}, {560, 260}, Qt::Vertical);

    // Status bar: code-value readout + signal
    m_readout = new QLabel;
    m_signalLabel = new QLabel;
    statusBar()->addWidget(m_readout, 1);
    statusBar()->addPermanentWidget(m_signalLabel);

    // Wiring
    connect(m_preview, &PreviewWidget::hoverInfo, this, [this](const QString &t) {
        m_readout->setText(t.isEmpty() ? QStringLiteral("Hover over the card to read exact code values.") : t);
    });
    connect(m_preview, &PreviewWidget::regionClicked, this, [this](const QString &key, const QString &label) {
        showExplain(key, label);
    });
    connect(m_preview, &PreviewWidget::layerClicked, this, &MainWindow::selectLayer);
    connect(m_preview, &PreviewWidget::layerMoved, this, [this](const QString &uid, double x, double y, bool finished) {
        modify(
            [&](CardTemplate &c) {
                if (LayerInstance *l = c.findLayer(uid)) {
                    l->props[QStringLiteral("x")] = x;
                    l->props[QStringLiteral("y")] = y;
                }
            },
            QStringLiteral("move:") + uid, false);
        m_props->updateValues({{QStringLiteral("x"), x}, {QStringLiteral("y"), y}});
        if (finished)
            m_lastMergeKey.clear();
    });

    connect(m_layers, &LayersPanel::selectionChanged, this, &MainWindow::selectLayer);
    connect(m_layers, &LayersPanel::visibilityChanged, this, [this](const QString &uid, bool vis) {
        const LayerInstance *l = m_card.findLayer(uid);
        if (!l || l->visible == vis)
            return;
        modify([&](CardTemplate &c) { c.findLayer(uid)->visible = vis; }, QString(), false);
    });
    connect(m_layers, &LayersPanel::renamed, this, [this](const QString &uid, const QString &name) {
        modify([&](CardTemplate &c) { c.findLayer(uid)->name = name; }, QString(), false);
    });
    connect(m_layers, &LayersPanel::addLayer, this, &MainWindow::addLayer);
    connect(m_layers, &LayersPanel::removeLayer, this, [this](const QString &uid) {
        modify([&](CardTemplate &c) { c.removeLayer(uid); });
        selectLayer(QString());
    });
    connect(m_layers, &LayersPanel::duplicateLayer, this, [this](const QString &uid) {
        QString newUid;
        modify([&](CardTemplate &c) {
            auto dup = [](LayerInstance l, auto &&self) -> LayerInstance {
                l.uid = LayerInstance::newUid();
                for (LayerInstance &ch : l.children)
                    ch = self(ch, self);
                return l;
            };
            for (int i = 0; i < c.layers.size(); ++i) {
                if (c.layers[i].uid == uid) {
                    LayerInstance d = dup(c.layers[i], dup);
                    d.name += QStringLiteral(" copy");
                    newUid = d.uid;
                    c.layers.insert(i + 1, d);
                    return;
                }
                for (int j = 0; j < c.layers[i].children.size(); ++j)
                    if (c.layers[i].children[j].uid == uid) {
                        LayerInstance d = dup(c.layers[i].children[j], dup);
                        d.name += QStringLiteral(" copy");
                        newUid = d.uid;
                        c.layers[i].children.insert(j + 1, d);
                        return;
                    }
            }
        });
        if (!newUid.isEmpty())
            selectLayer(newUid);
    });
    connect(m_layers, &LayersPanel::moveLayer, this, [this](const QString &uid, int delta) {
        modify([&](CardTemplate &c) {
            auto moveIn = [&](QVector<LayerInstance> &list) {
                for (int i = 0; i < list.size(); ++i)
                    if (list[i].uid == uid) {
                        const int j = i + delta;
                        if (j >= 0 && j < list.size())
                            list.move(i, j);
                        return true;
                    }
                return false;
            };
            if (moveIn(c.layers))
                return;
            for (LayerInstance &l : c.layers)
                if (moveIn(l.children))
                    return;
        }, QString(), false);
        m_layers->select(uid);
    });

    connect(m_library, &LibraryPanel::cardChosen, this, [this](const CardTemplate &card, const QString &path) {
        CardTemplate c = card;
        if (path.isEmpty()) {
            // Presets keep the current brand kit and text fields so you can rebrand quickly.
            c.brand = m_card.brand;
            c.fields = m_card.fields;
            c.format = m_card.format;
            c.signal = m_card.signal;
        }
        loadCard(c, path);
    });
    connect(m_library, &LibraryPanel::saveCurrentRequested, this, [this] {
        QString err;
        const QString path = LibraryPanel::saveToLibrary(m_card, &err);
        if (path.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("Save to My cards"), err);
            return;
        }
        m_library->refresh();
        statusBar()->showMessage(QStringLiteral("Saved “%1” to My cards.").arg(m_card.name), 4000);
    });

    connect(m_props, &PropertyEditor::valueChanged, this, [this](const QString &key, const QVariant &v) {
        const QString uid = m_selected;
        modify(
            [&](CardTemplate &c) {
                if (uid.isEmpty()) {
                    c.patternProps[key] = v;
                    // RP 219 requires −I and +Q to be selected together.
                    if (c.patternId == QLatin1String("smpte_rp219")) {
                        if (key == QLatin1String("sub2"))
                            c.patternProps[QStringLiteral("sub3")] = v.toString() == QLatin1String("minusI")
                                                                         ? QStringLiteral("plusQ")
                                                                         : QStringLiteral("black");
                        if (key == QLatin1String("sub3") && v.toString() == QLatin1String("plusQ"))
                            c.patternProps[QStringLiteral("sub2")] = QStringLiteral("minusI");
                        if (key == QLatin1String("sub3") && v.toString() == QLatin1String("black") &&
                            c.patternProps.value(QStringLiteral("sub2")).toString() == QLatin1String("minusI"))
                            c.patternProps[QStringLiteral("sub2")] = QStringLiteral("white75");
                    }
                } else if (LayerInstance *l = c.findLayer(uid)) {
                    l->props[key] = v;
                }
            },
            QStringLiteral("prop:%1:%2").arg(uid, key), false);
        if (uid.isEmpty() && m_card.patternId == QLatin1String("smpte_rp219") &&
            (key == QLatin1String("sub2") || key == QLatin1String("sub3")))
            m_props->updateValues(m_card.patternProps);
    });

    connect(m_outputs, &OutputManager::activeChanged, this, [this](int n) {
        m_liveButton->setChecked(n > 0);
        m_liveButton->setText(n > 0 ? QStringLiteral("● LIVE (%1)").arg(n) : QStringLiteral("Go live"));
    });
}

void MainWindow::buildActions()
{
    QSettings s;
    auto *tb = addToolBar(QStringLiteral("Main"));
    tb->setObjectName(QStringLiteral("mainToolbar"));
    tb->setMovable(false);
    tb->setToolButtonStyle(Qt::ToolButtonTextOnly);

    auto *file = menuBar()->addMenu(QStringLiteral("&File"));
    QAction *newAct = file->addAction(QStringLiteral("New card"), this, [this] {
        if (confirmDiscard())
            loadCard(defaultCard());
    });
    newAct->setShortcut(QKeySequence::New);
    QAction *openAct = file->addAction(QStringLiteral("Open…"), this, [this] {
        if (!confirmDiscard())
            return;
        QSettings st;
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Open card"), st.value(QStringLiteral("lastDir")).toString(),
                                                          QStringLiteral("Bars cards (*.bars);;All files (*)"));
        if (!path.isEmpty())
            openFile(path);
    });
    openAct->setShortcut(QKeySequence::Open);
    QAction *saveAct = file->addAction(QStringLiteral("Save"), this, [this] { save(false); });
    saveAct->setShortcut(QKeySequence::Save);
    QAction *saveAsAct = file->addAction(QStringLiteral("Save as…"), this, [this] { save(true); });
    saveAsAct->setShortcut(QKeySequence::SaveAs);
    file->addSeparator();
    QAction *exportAct = file->addAction(QStringLiteral("Export stills…"), this, [this] {
        ExportDialog d(m_card, m_preview->animationTime(), this);
        d.exec();
    });
    exportAct->setShortcut(QKeySequence(QStringLiteral("Ctrl+E")));
    file->addSeparator();
    QAction *quitAct = file->addAction(QStringLiteral("Quit"), this, &QWidget::close);
    quitAct->setShortcut(QKeySequence::Quit);

    auto *edit = menuBar()->addMenu(QStringLiteral("&Edit"));
    m_undoAct = edit->addAction(QStringLiteral("Undo"), this, &MainWindow::undo);
    m_undoAct->setShortcut(QKeySequence::Undo);
    m_redoAct = edit->addAction(QStringLiteral("Redo"), this, &MainWindow::redo);
    m_redoAct->setShortcut(QKeySequence::Redo);

    auto *cardMenu = menuBar()->addMenu(QStringLiteral("&Card"));
    QAction *settingsAct = cardMenu->addAction(QStringLiteral("Card settings…"), this, [this] {
        CardSettingsDialog d(m_card, this);
        if (d.exec() == QDialog::Accepted)
            modify([&](CardTemplate &c) { d.applyTo(c); });
    });
    settingsAct->setShortcut(QKeySequence(QStringLiteral("Ctrl+,")));
    QAction *brandAct = cardMenu->addAction(QStringLiteral("Brand kit…"), this, [this] {
        BrandKitDialog d(m_card.brand, this);
        if (d.exec() == QDialog::Accepted)
            modify([&](CardTemplate &c) { c.brand = d.kit(); });
    });
    brandAct->setShortcut(QKeySequence(QStringLiteral("Ctrl+B")));

    auto *view = menuBar()->addMenu(QStringLiteral("&View"));
    m_explainAct = view->addAction(QStringLiteral("Explain mode"));
    m_explainAct->setCheckable(true);
    m_explainAct->setShortcut(QKeySequence(QStringLiteral("F1")));
    m_explainAct->setToolTip(QStringLiteral("Click any part of the card to learn what it's for (F1)"));
    connect(m_explainAct, &QAction::toggled, this, &MainWindow::setExplainMode);
    m_playAct = view->addAction(QStringLiteral("Play animation"));
    m_playAct->setCheckable(true);
    m_playAct->setChecked(true);
    m_playAct->setShortcut(QKeySequence(QStringLiteral("Space")));
    connect(m_playAct, &QAction::toggled, m_preview, &PreviewWidget::setPlaying);
    m_fitAct = view->addAction(QStringLiteral("Fit to window"));
    m_fitAct->setCheckable(true);
    m_fitAct->setChecked(true);
    m_fitAct->setShortcut(QKeySequence(QStringLiteral("Ctrl+0")));
    m_fitAct->setToolTip(QStringLiteral("Off = 1:1 pixels, needed to judge fine detail like 1-pixel checkerboards"));
    connect(m_fitAct, &QAction::toggled, m_preview, &PreviewWidget::setZoomFit);
    m_expandAct = view->addAction(QStringLiteral("Show narrow range as a display would"));
    m_expandAct->setCheckable(true);
    m_expandAct->setChecked(s.value(QStringLiteral("view/expand"), true).toBool());
    m_expandAct->setToolTip(QStringLiteral("On: black looks black on your screen. Off: shows raw code values (narrow-range black looks grey)."));
    connect(m_expandAct, &QAction::toggled, this, [this](bool on) {
        m_preview->setExpandNarrow(on);
        QSettings().setValue(QStringLiteral("view/expand"), on);
    });
    m_preview->setExpandNarrow(m_expandAct->isChecked());

    auto *live = menuBar()->addMenu(QStringLiteral("&Live"));
    live->addAction(QStringLiteral("Live outputs…"), this, &MainWindow::showOutputsDialog)->setShortcut(QKeySequence(QStringLiteral("Ctrl+L")));
    live->addAction(QStringLiteral("Stop all outputs"), m_outputs, &OutputManager::stopAll)
        ->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+L")));

    auto *help = menuBar()->addMenu(QStringLiteral("&Help"));
    help->addAction(QStringLiteral("Glossary…"), this, [this] {
        GlossaryDialog d(skill(), this);
        d.exec();
    });
    help->addAction(QStringLiteral("About Bars"), this, [this] {
        QMessageBox::about(this, QStringLiteral("About Bars"),
                           QStringLiteral("<h3>Bars %1</h3><p>Broadcast and AV test card generator.</p>"
                                          "<p>SMPTE RP 219 bars are generated to the code values in SMPTE RP 219-2002 "
                                          "and checked by automated tests.</p>")
                               .arg(QStringLiteral(BARS_VERSION)));
    });

    // Toolbar
    tb->addAction(newAct);
    tb->addAction(openAct);
    tb->addAction(saveAct);
    tb->addSeparator();
    tb->addAction(m_undoAct);
    tb->addAction(m_redoAct);
    tb->addSeparator();
    tb->addAction(settingsAct);
    tb->addAction(brandAct);
    tb->addAction(exportAct);
    tb->addSeparator();
    tb->addAction(m_explainAct);
    tb->addAction(m_playAct);
    tb->addAction(m_fitAct);
    auto *spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    tb->addWidget(spacer);
    tb->addWidget(new QLabel(QStringLiteral("Skill level: ")));
    m_skill = new QComboBox;
    m_skill->addItem(QStringLiteral("Basic"), 0);
    m_skill->addItem(QStringLiteral("Operator"), 1);
    m_skill->addItem(QStringLiteral("Engineer"), 2);
    m_skill->setToolTip(QStringLiteral("Controls how many settings are shown and how detailed explanations are."));
    m_skill->setCurrentIndex(std::clamp(s.value(QStringLiteral("skill"), 1).toInt(), 0, 2));
    connect(m_skill, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int) {
        QSettings().setValue(QStringLiteral("skill"), skill());
        rebuildInspector();
        showExplain(m_explainKey, m_explainSubtitle);
    });
    tb->addWidget(m_skill);
    tb->addSeparator();
    m_liveButton = new QToolButton;
    m_liveButton->setObjectName(QStringLiteral("goLive"));
    m_liveButton->setText(QStringLiteral("Go live"));
    m_liveButton->setCheckable(true);
    m_liveButton->setToolTip(QStringLiteral("Send cards fullscreen to displays (Ctrl+L)"));
    connect(m_liveButton, &QToolButton::clicked, this, [this] {
        m_liveButton->setChecked(m_outputs->activeCount() > 0);
        showOutputsDialog();
    });
    tb->addWidget(m_liveButton);
}

void MainWindow::showOutputsDialog()
{
    m_outputs->setEditorCard(m_card, m_revision);
    if (!m_outputsDialog)
        m_outputsDialog = new OutputsDialog(m_outputs, this);
    m_outputsDialog->refresh();
    m_outputsDialog->show();
    m_outputsDialog->raise();
    m_outputsDialog->activateWindow();
}

void MainWindow::setExplainMode(bool on)
{
    m_preview->setExplainMode(on);
    if (m_explainAct->isChecked() != on)
        m_explainAct->setChecked(on);
    statusBar()->showMessage(on ? QStringLiteral("Explain mode: click any part of the card. Press F1 to leave.") : QString(), on ? 0 : 1);
}

void MainWindow::showExplain(const QString &key, const QString &subtitle)
{
    m_explainKey = key;
    m_explainSubtitle = subtitle;
    m_explain->setHtml(ExplainLibrary::toHtml(ExplainLibrary::instance().entry(key), skill(), subtitle));
}

void MainWindow::selectLayer(const QString &uid)
{
    m_selected = uid;
    m_layers->select(uid);
    m_preview->setSelectedLayer(uid);
    rebuildInspector();
    if (uid.isEmpty()) {
        showExplain(m_card.pattern()->explainKey(), m_card.pattern()->name());
    } else if (const LayerInstance *l = m_card.findLayer(uid)) {
        showExplain(QStringLiteral("layer.") + l->type, l->name);
    }
}

bool MainWindow::selectLayerNamed(const QString &name)
{
    std::function<const LayerInstance *(const QVector<LayerInstance> &)> find = [&](const QVector<LayerInstance> &list) -> const LayerInstance * {
        for (const LayerInstance &l : list) {
            if (l.name.compare(name, Qt::CaseInsensitive) == 0)
                return &l;
            if (const LayerInstance *c = find(l.children))
                return c;
        }
        return nullptr;
    };
    if (const LayerInstance *l = find(m_card.layers)) {
        selectLayer(l->uid);
        return true;
    }
    return false;
}

void MainWindow::addLayer(const QString &type, const QVariantMap &props, const QString &name, bool inside)
{
    LayerInstance l = LayerInstance::create(type, name, props);
    const QString parent = m_selected;
    modify([&](CardTemplate &c) {
        if (inside) {
            if (LayerInstance *p = c.findLayer(parent)) {
                p->children.push_back(l);
                return;
            }
        }
        c.layers.push_back(l);
    });
    selectLayer(l.uid);
}

void MainWindow::modify(const std::function<void(CardTemplate &)> &fn, const QString &mergeKey, bool rebuild)
{
    const bool merge = !mergeKey.isEmpty() && mergeKey == m_lastMergeKey && m_mergeTimer.elapsed() < 1500;
    if (!merge) {
        m_undo.push_back(m_card.toJson());
        if (m_undo.size() > 200)
            m_undo.removeFirst();
        m_redo.clear();
    }
    m_lastMergeKey = mergeKey;
    m_mergeTimer.restart();
    fn(m_card);
    m_dirty = true;
    cardChanged(rebuild);
}

void MainWindow::cardChanged(bool rebuild)
{
    ++m_revision;
    m_preview->setCard(&m_card, m_revision);
    updateWarnings();
    QSet<QString> warned;
    for (const ProtectionWarning &w : m_warnings)
        warned.insert(w.layerUid);
    m_layers->setCard(m_card, warned);
    if (!m_selected.isEmpty() && !m_card.findLayer(m_selected))
        m_selected.clear();
    m_layers->select(m_selected);
    m_outputs->setEditorCard(m_card, m_revision);
    m_signalLabel->setText(QStringLiteral("%1  ·  %2").arg(m_card.format.label(), m_card.signal.describe()));
    m_undoAct->setEnabled(!m_undo.isEmpty());
    m_redoAct->setEnabled(!m_redo.isEmpty());
    if (rebuild)
        rebuildInspector();
    updateTitle();
}

void MainWindow::updateWarnings()
{
    m_warnings = checkProtection(m_card, m_card.format.size(), &m_preview->imageCache());
    m_preview->setWarnings(m_warnings);
    if (m_warnings.isEmpty()) {
        m_warningBar->hide();
        return;
    }
    QStringList lines;
    for (const ProtectionWarning &w : m_warnings)
        lines << QStringLiteral("⚠ ") + w.message.toHtmlEscaped();
    lines << QStringLiteral("<span style='color:#c9a85a'>Fine for a branded card. To silence a warning, tick “Allow over "
                            "measurement areas” on that layer (Operator level).</span>");
    m_warningBar->setText(lines.join(QStringLiteral("<br>")));
    m_warningBar->show();
}

void MainWindow::rebuildInspector()
{
    if (m_selected.isEmpty()) {
        // Pattern chooser above the pattern's own settings.
        auto *header = new QWidget;
        auto *h = new QHBoxLayout(header);
        h->setContentsMargins(0, 0, 0, 4);
        h->addWidget(new QLabel(QStringLiteral("<b>Background pattern</b>")));
        auto *combo = new QComboBox;
        QString lastCat;
        for (const Pattern *p : PatternRegistry::all()) {
            if (p->category() != lastCat) {
                if (!lastCat.isEmpty())
                    combo->insertSeparator(combo->count());
                lastCat = p->category();
            }
            combo->addItem(p->name(), p->id());
        }
        combo->setCurrentIndex(combo->findData(m_card.patternId));
        h->addWidget(combo, 1);
        connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this, combo](int) {
            const QString id = combo->currentData().toString();
            QTimer::singleShot(0, this, [this, id] {
                modify([&](CardTemplate &c) {
                    c.patternId = id;
                    c.patternProps.clear();
                });
                showExplain(m_card.pattern()->explainKey(), m_card.pattern()->name());
            });
        });
        m_props->setHeaderWidget(header);
        m_props->setSchema(m_card.pattern()->schema(), m_card.patternProps, &m_card.brand, skill());
        return;
    }
    const LayerInstance *l = m_card.findLayer(m_selected);
    const LayerType *t = l ? LayerRegistry::find(l->type) : nullptr;
    if (!t) {
        m_props->clear();
        return;
    }
    auto *header = new QLabel(QStringLiteral("<b>%1</b> <span style='color:#8a93a0'>· %2</span>")
                                  .arg(l->name.toHtmlEscaped(), t->name().toHtmlEscaped()));
    m_props->setHeaderWidget(header);
    m_props->setSchema(t->fullSchema(), l->props, &m_card.brand, skill());
}

void MainWindow::updateTitle()
{
    const QString name = m_path.isEmpty() ? m_card.name : QFileInfo(m_path).fileName();
    setWindowTitle(QStringLiteral("%1%2 — Bars").arg(name, m_dirty ? QStringLiteral(" •") : QString()));
}

void MainWindow::undo()
{
    if (m_undo.isEmpty())
        return;
    m_redo.push_back(m_card.toJson());
    m_card = CardTemplate::fromJson(m_undo.takeLast());
    m_lastMergeKey.clear();
    m_dirty = true;
    cardChanged(true);
}

void MainWindow::redo()
{
    if (m_redo.isEmpty())
        return;
    m_undo.push_back(m_card.toJson());
    m_card = CardTemplate::fromJson(m_redo.takeLast());
    m_lastMergeKey.clear();
    m_dirty = true;
    cardChanged(true);
}

void MainWindow::loadCard(const CardTemplate &card, const QString &path)
{
    m_undo.push_back(m_card.toJson());
    m_redo.clear();
    m_card = card;
    m_path = path;
    m_selected.clear();
    m_lastMergeKey.clear();
    cardChanged(true);
    m_dirty = false;
    updateTitle();
    showExplain(m_card.pattern()->explainKey(), m_card.pattern()->name());
}

bool MainWindow::openFile(const QString &path)
{
    CardTemplate c;
    QString err;
    if (!CardTemplate::load(path, &c, &err)) {
        QMessageBox::warning(this, QStringLiteral("Open card"), QStringLiteral("Could not open %1:\n%2").arg(path, err));
        return false;
    }
    QSettings().setValue(QStringLiteral("lastDir"), QFileInfo(path).absolutePath());
    loadCard(c, path);
    return true;
}

bool MainWindow::save(bool saveAs)
{
    QString path = m_path;
    if (saveAs || path.isEmpty()) {
        QSettings st;
        const QString start = QDir(st.value(QStringLiteral("lastDir")).toString()).filePath(m_card.name + QStringLiteral(".bars"));
        path = QFileDialog::getSaveFileName(this, QStringLiteral("Save card"), start, QStringLiteral("Bars cards (*.bars)"));
        if (path.isEmpty())
            return false;
        if (!path.endsWith(QLatin1String(".bars"), Qt::CaseInsensitive))
            path += QStringLiteral(".bars");
    }
    QString err;
    if (!m_card.save(path, &err)) {
        QMessageBox::warning(this, QStringLiteral("Save card"), err);
        return false;
    }
    QSettings().setValue(QStringLiteral("lastDir"), QFileInfo(path).absolutePath());
    m_path = path;
    m_dirty = false;
    updateTitle();
    statusBar()->showMessage(QStringLiteral("Saved %1").arg(QDir::toNativeSeparators(path)), 4000);
    return true;
}

bool MainWindow::confirmDiscard()
{
    if (!m_dirty)
        return true;
    const auto r = QMessageBox::question(this, QStringLiteral("Unsaved changes"),
                                         QStringLiteral("Save changes to “%1” first?").arg(m_card.name),
                                         QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (r == QMessageBox::Save)
        return save(false);
    return r == QMessageBox::Discard;
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    if (!confirmDiscard()) {
        e->ignore();
        return;
    }
    m_outputs->stopAll();
    QSettings s;
    s.setValue(QStringLiteral("window/geometry"), saveGeometry());
    s.setValue(QStringLiteral("window/state"), saveState());
    e->accept();
}
