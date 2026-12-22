#include "outputs.h"

#include "canvas.h"
#include "librarypanel.h"
#include "presets.h"

#include <algorithm>
#include <cmath>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QGuiApplication>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace bars;

double appClockSeconds()
{
    static QElapsedTimer clock = [] {
        QElapsedTimer t;
        t.start();
        return t;
    }();
    return clock.elapsed() / 1000.0;
}

// ---------------------------------------------------------------- OutputWindow
OutputWindow::OutputWindow(QScreen *screen, QWindow *parent)
    : QRasterWindow(parent)
    , m_screenName(screen ? screen->name() : QString())
{
    setScreen(screen);
    setFlags(Qt::Window | Qt::FramelessWindowHint);
    if (screen)
        setGeometry(screen->geometry());
    setCursor(Qt::BlankCursor);
    setTitle(QStringLiteral("Bars output — %1").arg(m_screenName));
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, [this] { update(); });
}

void OutputWindow::setCard(const CardTemplate &card, quint64 revision)
{
    m_card = card;
    m_revision = revision ? revision : m_revision + 1;
    updateTimer();
    update();
}

void OutputWindow::setOutputName(const QString &name)
{
    m_name = name;
    ++m_revision;
    update();
}

void OutputWindow::setRange(Range r)
{
    m_range = r;
    update();
}

void OutputWindow::updateTimer()
{
    if (Renderer::isAnimated(m_card)) {
        const double hz = screen() ? std::max(24.0, double(screen()->refreshRate())) : 60.0;
        m_timer.setInterval(std::max(4, int(1000.0 / hz)));
        if (!m_timer.isActive())
            m_timer.start();
    } else {
        m_timer.stop();
    }
}

void OutputWindow::paintEvent(QPaintEvent *)
{
    const qreal dpr = devicePixelRatio();
    const QSize phys(int(std::lround(width() * dpr)), int(std::lround(height() * dpr)));
    // Desktop outputs are 8-bit; the range decides whether black sits at 0 or 16.
    SignalFormat fmt{m_card.signal.colorimetry, m_range, 8};
    RenderTarget target{phys, fmt, m_name, false};
    QImage img = m_renderer.render(m_card, target, appClockSeconds(), QDateTime::currentDateTime(), m_revision);
    img.setDevicePixelRatio(dpr);
    QPainter p(this);
    p.drawImage(QPointF(0, 0), img);
}

void OutputWindow::keyPressEvent(QKeyEvent *e)
{
    if (e->key() == Qt::Key_Escape)
        emit closeRequested();
    else
        QRasterWindow::keyPressEvent(e);
}

// ---------------------------------------------------------------- OutputManager
OutputManager::OutputManager(QObject *parent)
    : QObject(parent)
{
}

OutputManager::~OutputManager() { stopAll(); }

bool OutputManager::cardFor(const OutputConfig &c, CardTemplate *out) const
{
    if (c.source == QLatin1String("editor")) {
        *out = m_editorCard;
        return true;
    }
    if (c.source.startsWith(QLatin1String("preset:"))) {
        const auto presets = builtinPresets();
        const int i = c.source.mid(7).toInt();
        if (i >= 0 && i < presets.size()) {
            *out = presets[i].card;
            out->brand = m_editorCard.brand; // presets pick up the current brand kit
            out->fields = m_editorCard.fields;
            return true;
        }
        return false;
    }
    return CardTemplate::load(c.source, out);
}

void OutputManager::apply(const QVector<OutputConfig> &configs)
{
    m_configs = configs;
    const auto screens = QGuiApplication::screens();
    for (const OutputConfig &c : configs) {
        QPointer<OutputWindow> &w = m_windows[c.screenName];
        if (!c.enabled) {
            if (w) {
                w->close();
                w->deleteLater();
            }
            w = nullptr;
            continue;
        }
        QScreen *screen = nullptr;
        for (QScreen *s : screens)
            if (s->name() == c.screenName)
                screen = s;
        if (!screen)
            continue;
        if (!w) {
            w = new OutputWindow(screen);
            const QString name = c.screenName;
            connect(w, &OutputWindow::closeRequested, this, [this, name] {
                for (OutputConfig &cfg : m_configs)
                    if (cfg.screenName == name)
                        cfg.enabled = false;
                if (QPointer<OutputWindow> win = m_windows.take(name)) {
                    win->close();
                    win->deleteLater();
                }
                emit activeChanged(activeCount());
            });
        }
        CardTemplate card;
        if (!cardFor(c, &card))
            card = m_editorCard;
        w->setOutputName(c.outputName.isEmpty() ? screen->name() : c.outputName);
        w->setRange(c.range);
        w->setCard(card, c.source == QLatin1String("editor") ? m_editorRevision : 0);
        w->showFullScreen();
        w->raise();
    }
    emit activeChanged(activeCount());
}

void OutputManager::setEditorCard(const CardTemplate &card, quint64 revision)
{
    m_editorCard = card;
    m_editorRevision = revision;
    for (const OutputConfig &c : m_configs) {
        if (!c.enabled)
            continue;
        if (QPointer<OutputWindow> w = m_windows.value(c.screenName)) {
            if (c.source == QLatin1String("editor"))
                w->setCard(card, revision);
        }
    }
}

void OutputManager::stopAll()
{
    for (OutputConfig &c : m_configs)
        c.enabled = false;
    for (auto it = m_windows.begin(); it != m_windows.end(); ++it)
        if (it.value()) {
            it.value()->close();
            it.value()->deleteLater();
        }
    m_windows.clear();
    emit activeChanged(0);
}

int OutputManager::activeCount() const
{
    int n = 0;
    for (auto it = m_windows.begin(); it != m_windows.end(); ++it)
        if (it.value())
            ++n;
    return n;
}

// ---------------------------------------------------------------- OutputsDialog
OutputsDialog::OutputsDialog(OutputManager *manager, QWidget *parent)
    : QDialog(parent)
    , m_manager(manager)
{
    setWindowTitle(QStringLiteral("Live outputs"));
    resize(860, 340);
    auto *v = new QVBoxLayout(this);
    auto *intro = new QLabel(QStringLiteral(
        "Choose which displays show a card fullscreen. Each output can show a different card and its own name "
        "(used by the {output} token). Press <b>Esc</b> on an output to take it down."));
    intro->setWordWrap(true);
    v->addWidget(intro);
    m_table = new QTableWidget(0, 5);
    m_table->setHorizontalHeaderLabels({QStringLiteral("Live"), QStringLiteral("Display"), QStringLiteral("Card"),
                                        QStringLiteral("Output name"), QStringLiteral("Range")});
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_table->verticalHeader()->hide();
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    v->addWidget(m_table, 1);
    auto *rangeHint = new QLabel(QStringLiteral(
        "<b>Range:</b> computer monitors, projectors and most LED processors expect <i>Full</i>. Choose <i>Narrow</i> only "
        "when the display or converter expects video levels (black at 16)."));
    rangeHint->setWordWrap(true);
    rangeHint->setObjectName(QStringLiteral("hint"));
    v->addWidget(rangeHint);
    m_status = new QLabel;
    v->addWidget(m_status);

    auto *buttons = new QDialogButtonBox;
    auto *identifyBtn = buttons->addButton(QStringLiteral("Identify displays"), QDialogButtonBox::ActionRole);
    auto *stopBtn = buttons->addButton(QStringLiteral("Stop all"), QDialogButtonBox::ActionRole);
    auto *goBtn = buttons->addButton(QStringLiteral("Go live / update"), QDialogButtonBox::AcceptRole);
    buttons->addButton(QDialogButtonBox::Close);
    goBtn->setDefault(true);
    v->addWidget(buttons);
    connect(identifyBtn, &QPushButton::clicked, this, &OutputsDialog::identify);
    connect(stopBtn, &QPushButton::clicked, this, [this] {
        m_manager->stopAll();
        refresh();
    });
    connect(goBtn, &QPushButton::clicked, this, [this] {
        m_manager->apply(collect());
        refresh();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_manager, &OutputManager::activeChanged, this, [this](int n) {
        m_status->setText(n ? QStringLiteral("%1 output(s) live.").arg(n) : QStringLiteral("No outputs live."));
    });
    connect(qApp, &QGuiApplication::screenAdded, this, &OutputsDialog::refresh);
    connect(qApp, &QGuiApplication::screenRemoved, this, &OutputsDialog::refresh);
    refresh();
}

void OutputsDialog::refresh()
{
    const QVector<OutputConfig> existing = m_manager->configs();
    const auto screens = QGuiApplication::screens();
    const auto presets = builtinPresets();
    const QStringList userCards = LibraryPanel::userCardFiles();
    m_table->setRowCount(int(screens.size()));
    for (int row = 0; row < screens.size(); ++row) {
        QScreen *s = screens[row];
        OutputConfig cfg;
        cfg.screenName = s->name();
        cfg.outputName = QStringLiteral("Output %1").arg(row + 1);
        for (const OutputConfig &c : existing)
            if (c.screenName == s->name())
                cfg = c;

        auto *live = new QCheckBox;
        live->setChecked(cfg.enabled);
        auto *liveWrap = new QWidget;
        auto *lw = new QHBoxLayout(liveWrap);
        lw->setContentsMargins(8, 0, 0, 0);
        lw->addWidget(live);
        m_table->setCellWidget(row, 0, liveWrap);

        const QSize px = s->size() * s->devicePixelRatio();
        auto *disp = new QTableWidgetItem(QStringLiteral("%1 %2  ·  %3×%4 @ %5 Hz")
                                              .arg(row + 1)
                                              .arg(s->name())
                                              .arg(px.width())
                                              .arg(px.height())
                                              .arg(s->refreshRate(), 0, 'f', 2));
        disp->setData(Qt::UserRole, s->name());
        disp->setFlags(Qt::ItemIsEnabled);
        m_table->setItem(row, 1, disp);

        auto *card = new QComboBox;
        card->addItem(QStringLiteral("Editor card (follows your edits)"), QStringLiteral("editor"));
        card->insertSeparator(card->count());
        for (int i = 0; i < presets.size(); ++i)
            card->addItem(presets[i].card.name, QStringLiteral("preset:%1").arg(i));
        if (!userCards.isEmpty()) {
            card->insertSeparator(card->count());
            for (const QString &f : userCards)
                card->addItem(QStringLiteral("My cards: %1").arg(QFileInfo(f).completeBaseName()), f);
        }
        card->setCurrentIndex(std::max(0, card->findData(cfg.source)));
        m_table->setCellWidget(row, 2, card);

        auto *name = new QLineEdit(cfg.outputName);
        m_table->setCellWidget(row, 3, name);

        auto *range = new QComboBox;
        range->addItem(QStringLiteral("Full (PC / LED)"), int(Range::Full));
        range->addItem(QStringLiteral("Narrow (video levels)"), int(Range::Narrow));
        range->setCurrentIndex(cfg.range == Range::Narrow ? 1 : 0);
        m_table->setCellWidget(row, 4, range);
    }
    const int n = m_manager->activeCount();
    m_status->setText(n ? QStringLiteral("%1 output(s) live.").arg(n) : QStringLiteral("No outputs live."));
}

QVector<OutputConfig> OutputsDialog::collect() const
{
    QVector<OutputConfig> out;
    for (int row = 0; row < m_table->rowCount(); ++row) {
        OutputConfig c;
        c.screenName = m_table->item(row, 1)->data(Qt::UserRole).toString();
        c.enabled = m_table->cellWidget(row, 0)->findChild<QCheckBox *>()->isChecked();
        c.source = qobject_cast<QComboBox *>(m_table->cellWidget(row, 2))->currentData().toString();
        c.outputName = qobject_cast<QLineEdit *>(m_table->cellWidget(row, 3))->text();
        c.range = Range(qobject_cast<QComboBox *>(m_table->cellWidget(row, 4))->currentData().toInt());
        out.push_back(c);
    }
    return out;
}

void OutputsDialog::identify()
{
    const auto screens = QGuiApplication::screens();
    for (int i = 0; i < screens.size(); ++i) {
        auto *w = new QLabel;
        w->setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
        w->setAttribute(Qt::WA_DeleteOnClose);
        w->setAlignment(Qt::AlignCenter);
        w->setText(QStringLiteral("<div style='font-size:96px;font-weight:700'>%1</div><div style='font-size:22px'>%2</div>")
                       .arg(i + 1)
                       .arg(screens[i]->name()));
        w->setStyleSheet(QStringLiteral("background:#ffb000;color:#111;padding:30px;border-radius:12px"));
        w->resize(320, 240);
        const QRect g = screens[i]->geometry();
        w->move(g.center() - QPoint(160, 120));
        w->show();
        QTimer::singleShot(2500, w, &QWidget::close);
    }
}
