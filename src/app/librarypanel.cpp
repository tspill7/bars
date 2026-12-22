#include "librarypanel.h"

#include "presets.h"

#include <algorithm>
#include <cmath>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QMenu>
#include <QMessageBox>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

using namespace bars;

static const int KindRole = Qt::UserRole + 1; // "preset" / "file"
static const int DataRole = Qt::UserRole + 2;

QString LibraryPanel::userCardsDir()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/cards");
    QDir().mkpath(dir);
    return dir;
}

QStringList LibraryPanel::userCardFiles()
{
    QDir d(userCardsDir());
    QStringList out;
    for (const QFileInfo &fi : d.entryInfoList({QStringLiteral("*.bars")}, QDir::Files, QDir::Name | QDir::IgnoreCase))
        out << fi.absoluteFilePath();
    return out;
}

QString LibraryPanel::saveToLibrary(const CardTemplate &card, QString *error)
{
    QString base = card.name;
    base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9 ._-]+")), QStringLiteral("-"));
    base = base.trimmed();
    if (base.isEmpty())
        base = QStringLiteral("Card");
    const QString path = QDir(userCardsDir()).filePath(base + QStringLiteral(".bars"));
    if (!card.save(path, error))
        return {};
    return path;
}

LibraryPanel::LibraryPanel(QWidget *parent)
    : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    m_tree = new QTreeWidget;
    m_tree->setHeaderHidden(true);
    m_tree->setIndentation(12);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->setToolTip(QStringLiteral("Double-click to open a card"));
    v->addWidget(m_tree, 1);
    auto *bar = new QWidget;
    auto *h = new QHBoxLayout(bar);
    h->setContentsMargins(4, 4, 4, 4);
    auto *save = new QToolButton;
    save->setText(QStringLiteral("Save current to My cards"));
    auto *reveal = new QToolButton;
    reveal->setText(QStringLiteral("Open folder"));
    h->addWidget(save);
    h->addStretch(1);
    h->addWidget(reveal);
    v->addWidget(bar);

    connect(save, &QToolButton::clicked, this, &LibraryPanel::saveCurrentRequested);
    connect(reveal, &QToolButton::clicked, this, [] { QDesktopServices::openUrl(QUrl::fromLocalFile(userCardsDir())); });
    connect(m_tree, &QTreeWidget::itemActivated, this, [this](QTreeWidgetItem *it) {
        const QString kind = it->data(0, KindRole).toString();
        if (kind == QLatin1String("preset")) {
            const auto presets = builtinPresets();
            const int i = it->data(0, DataRole).toInt();
            if (i >= 0 && i < presets.size())
                emit cardChosen(presets[i].card, QString());
        } else if (kind == QLatin1String("file")) {
            CardTemplate t;
            QString err;
            const QString path = it->data(0, DataRole).toString();
            if (CardTemplate::load(path, &t, &err))
                emit cardChosen(t, path);
            else
                QMessageBox::warning(this, QStringLiteral("Open card"), err);
        }
    });
    connect(m_tree, &QTreeWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QTreeWidgetItem *it = m_tree->itemAt(pos);
        if (!it || it->data(0, KindRole).toString() != QLatin1String("file"))
            return;
        QMenu menu;
        QAction *del = menu.addAction(QStringLiteral("Delete from My cards…"));
        if (menu.exec(m_tree->viewport()->mapToGlobal(pos)) == del) {
            const QString path = it->data(0, DataRole).toString();
            if (QMessageBox::question(this, QStringLiteral("Delete card"),
                                      QStringLiteral("Delete “%1” from My cards? This can't be undone.")
                                          .arg(QFileInfo(path).completeBaseName())) == QMessageBox::Yes) {
                QFile::remove(path);
                refresh();
            }
        }
    });
    refresh();
}

void LibraryPanel::refresh()
{
    m_tree->clear();
    const auto presets = builtinPresets();
    QHash<QString, QTreeWidgetItem *> cats;
    for (int i = 0; i < presets.size(); ++i) {
        QTreeWidgetItem *cat = cats.value(presets[i].category);
        if (!cat) {
            cat = new QTreeWidgetItem(m_tree, {presets[i].category});
            cat->setFlags(Qt::ItemIsEnabled);
            QFont f = cat->font(0);
            f.setBold(true);
            cat->setFont(0, f);
            cat->setExpanded(true);
            cats.insert(presets[i].category, cat);
        }
        auto *it = new QTreeWidgetItem(cat, {presets[i].card.name});
        it->setData(0, KindRole, QStringLiteral("preset"));
        it->setData(0, DataRole, i);
    }
    auto *mine = new QTreeWidgetItem(m_tree, {QStringLiteral("My cards")});
    mine->setFlags(Qt::ItemIsEnabled);
    QFont f = mine->font(0);
    f.setBold(true);
    mine->setFont(0, f);
    const QStringList files = userCardFiles();
    for (const QString &file : files) {
        auto *it = new QTreeWidgetItem(mine, {QFileInfo(file).completeBaseName()});
        it->setData(0, KindRole, QStringLiteral("file"));
        it->setData(0, DataRole, file);
        it->setToolTip(0, file);
    }
    if (files.isEmpty()) {
        auto *it = new QTreeWidgetItem(mine, {QStringLiteral("(none yet)")});
        it->setFlags(Qt::ItemIsEnabled);
        it->setForeground(0, QColor(0x7d, 0x86, 0x92));
    }
    mine->setExpanded(true);
}
