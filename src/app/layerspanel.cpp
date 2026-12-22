#include "layerspanel.h"

#include "layer.h"
#include "pattern.h"

#include <algorithm>
#include <cmath>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMenu>
#include <QStyle>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

using namespace bars;

static const int UidRole = Qt::UserRole + 1;

LayersPanel::LayersPanel(QWidget *parent)
    : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    m_tree = new QTreeWidget;
    m_tree->setHeaderHidden(true);
    m_tree->setColumnCount(1);
    m_tree->setRootIsDecorated(true);
    m_tree->setIndentation(16);
    m_tree->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    v->addWidget(m_tree, 1);

    auto *bar = new QWidget;
    auto *h = new QHBoxLayout(bar);
    h->setContentsMargins(4, 4, 4, 4);
    h->setSpacing(2);
    auto mk = [&](const QString &text, const QString &tip) {
        auto *b = new QToolButton;
        b->setText(text);
        b->setToolTip(tip);
        h->addWidget(b);
        return b;
    };
    m_add = mk(QStringLiteral("＋ Add"), QStringLiteral("Add a layer on top"));
    m_add->setPopupMode(QToolButton::InstantPopup);
    m_addInside = mk(QStringLiteral("＋ Inside"), QStringLiteral("Add content inside the selected motion element"));
    m_addInside->setPopupMode(QToolButton::InstantPopup);
    h->addStretch(1);
    m_up = mk(QStringLiteral("▲"), QStringLiteral("Move up"));
    m_down = mk(QStringLiteral("▼"), QStringLiteral("Move down"));
    m_dup = mk(QStringLiteral("⧉"), QStringLiteral("Duplicate"));
    m_remove = mk(QStringLiteral("✕"), QStringLiteral("Delete layer"));
    v->addWidget(bar);

    // Add menu: layer types plus handy presets.
    auto *menu = new QMenu(m_add);
    auto addAction = [this](QMenu *m, const QString &label, const QString &type, const QVariantMap &props, bool inside) {
        QAction *a = m->addAction(label);
        connect(a, &QAction::triggered, this, [=] { emit addLayer(type, props, label, inside); });
    };
    addAction(menu, QStringLiteral("Centre motion element (star)"), QStringLiteral("motion"), {}, false);
    addAction(menu, QStringLiteral("Logo"), QStringLiteral("image"), {}, false);
    addAction(menu, QStringLiteral("Text"), QStringLiteral("text"), {{QStringLiteral("text"), QStringLiteral("{show}")}}, false);
    addAction(menu, QStringLiteral("Output name"), QStringLiteral("text"),
              {{QStringLiteral("text"), QStringLiteral("{output}")}, {QStringLiteral("y"), 12}}, false);
    addAction(menu, QStringLiteral("Clock"), QStringLiteral("text"),
              {{QStringLiteral("text"), QStringLiteral("{time}")}, {QStringLiteral("y"), 88}, {QStringLiteral("size"), 4}}, false);
    addAction(menu, QStringLiteral("Timecode"), QStringLiteral("text"),
              {{QStringLiteral("text"), QStringLiteral("{timecode}")}, {QStringLiteral("y"), 88}, {QStringLiteral("size"), 4}}, false);
    addAction(menu, QStringLiteral("Signal info"), QStringLiteral("text"),
              {{QStringLiteral("text"), QStringLiteral("{format} · {signal}")}, {QStringLiteral("y"), 94}, {QStringLiteral("size"), 2.5},
               {QStringLiteral("bold"), false}},
              false);
    menu->addSeparator();
    addAction(menu, QStringLiteral("Box"), QStringLiteral("box"), {}, false);
    addAction(menu, QStringLiteral("Circle"), QStringLiteral("circle"), {}, false);
    addAction(menu, QStringLiteral("Safe areas & aspect markers"), QStringLiteral("safearea"), {}, false);
    addAction(menu, QStringLiteral("Motion bar (frozen-frame check)"), QStringLiteral("motionbar"), {}, false);
    m_add->setMenu(menu);

    auto *inside = new QMenu(m_addInside);
    addAction(inside, QStringLiteral("Logo"), QStringLiteral("image"), {{QStringLiteral("height"), 42}}, true);
    addAction(inside, QStringLiteral("Text"), QStringLiteral("text"),
              {{QStringLiteral("text"), QStringLiteral("{output}")}, {QStringLiteral("size"), 14}, {QStringLiteral("box"), false}}, true);
    addAction(inside, QStringLiteral("Box"), QStringLiteral("box"), {{QStringLiteral("width"), 60}, {QStringLiteral("height"), 20}}, true);
    addAction(inside, QStringLiteral("Circle"), QStringLiteral("circle"), {{QStringLiteral("diameter"), 80}}, true);
    m_addInside->setMenu(inside);

    connect(m_tree, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *cur) {
        if (m_updating || !cur)
            return;
        m_selected = cur->data(0, UidRole).toString();
        updateButtons();
        emit selectionChanged(m_selected);
    });
    connect(m_tree, &QTreeWidget::itemChanged, this, [this](QTreeWidgetItem *item, int) {
        if (m_updating)
            return;
        const QString uid = item->data(0, UidRole).toString();
        if (uid.isEmpty())
            return;
        emit visibilityChanged(uid, item->checkState(0) == Qt::Checked);
        const QString name = item->text(0).trimmed();
        if (m_card) {
            const LayerInstance *l = m_card->findLayer(uid);
            if (l && l->name != name && !name.isEmpty())
                emit renamed(uid, name);
        }
    });
    connect(m_remove, &QToolButton::clicked, this, [this] { if (!m_selected.isEmpty()) emit removeLayer(m_selected); });
    connect(m_dup, &QToolButton::clicked, this, [this] { if (!m_selected.isEmpty()) emit duplicateLayer(m_selected); });
    connect(m_up, &QToolButton::clicked, this, [this] { if (!m_selected.isEmpty()) emit moveLayer(m_selected, +1); });
    connect(m_down, &QToolButton::clicked, this, [this] { if (!m_selected.isEmpty()) emit moveLayer(m_selected, -1); });
    updateButtons();
}

static QString typeHint(const QString &type)
{
    const LayerType *t = LayerRegistry::find(type);
    return t ? t->name() : type;
}

void LayersPanel::setCard(const CardTemplate &card, const QSet<QString> &warned)
{
    m_card = &card;
    m_updating = true;
    m_tree->clear();
    auto makeItem = [&](const LayerInstance &l) {
        auto *it = new QTreeWidgetItem;
        it->setText(0, l.name.isEmpty() ? typeHint(l.type) : l.name);
        it->setData(0, UidRole, l.uid);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable | Qt::ItemIsUserCheckable);
        it->setCheckState(0, l.visible ? Qt::Checked : Qt::Unchecked);
        QString tip = typeHint(l.type);
        if (warned.contains(l.uid)) {
            it->setIcon(0, style()->standardIcon(QStyle::SP_MessageBoxWarning));
            tip += QStringLiteral(" — covers measurement areas");
        }
        it->setToolTip(0, tip);
        return it;
    };
    for (int i = int(card.layers.size()) - 1; i >= 0; --i) {
        const LayerInstance &l = card.layers[i];
        QTreeWidgetItem *it = makeItem(l);
        for (int c = int(l.children.size()) - 1; c >= 0; --c)
            it->addChild(makeItem(l.children[c]));
        m_tree->addTopLevelItem(it);
        it->setExpanded(true);
    }
    auto *bg = new QTreeWidgetItem;
    bg->setText(0, QStringLiteral("Background: %1").arg(card.pattern()->name()));
    bg->setData(0, UidRole, QString());
    bg->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    QFont f = bg->font(0);
    f.setItalic(true);
    bg->setFont(0, f);
    m_tree->addTopLevelItem(bg);
    if (!m_selected.isEmpty() && !card.findLayer(m_selected))
        m_selected.clear();
    if (QTreeWidgetItem *sel = itemFor(m_selected))
        m_tree->setCurrentItem(sel);
    m_updating = false;
    updateButtons();
}

QTreeWidgetItem *LayersPanel::itemFor(const QString &uid) const
{
    QTreeWidgetItemIterator it(m_tree);
    while (*it) {
        if ((*it)->data(0, UidRole).toString() == uid)
            return *it;
        ++it;
    }
    return nullptr;
}

void LayersPanel::select(const QString &uid)
{
    m_selected = uid;
    m_updating = true;
    if (QTreeWidgetItem *it = itemFor(uid))
        m_tree->setCurrentItem(it);
    m_updating = false;
    updateButtons();
}

void LayersPanel::updateButtons()
{
    const bool layer = !m_selected.isEmpty();
    m_remove->setEnabled(layer);
    m_dup->setEnabled(layer);
    m_up->setEnabled(layer);
    m_down->setEnabled(layer);
    bool container = false;
    if (layer && m_card) {
        const LayerInstance *l = m_card->findLayer(m_selected);
        const LayerType *t = l ? LayerRegistry::find(l->type) : nullptr;
        container = t && t->acceptsChildren();
    }
    m_addInside->setEnabled(container);
}
