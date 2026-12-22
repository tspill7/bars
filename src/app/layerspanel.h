#pragma once

#include "cardtemplate.h"

#include <QSet>
#include <QWidget>

class QTreeWidget;
class QTreeWidgetItem;
class QToolButton;

// Layer stack: top layer first, background pattern last. Container layers (the centre
// motion element) show their content as children.
class LayersPanel : public QWidget
{
    Q_OBJECT
public:
    explicit LayersPanel(QWidget *parent = nullptr);
    void setCard(const bars::CardTemplate &card, const QSet<QString> &warned);
    void select(const QString &uid); // "" = background pattern
    QString selected() const { return m_selected; }

signals:
    void selectionChanged(const QString &uid);
    void visibilityChanged(const QString &uid, bool visible);
    void renamed(const QString &uid, const QString &name);
    void addLayer(const QString &type, const QVariantMap &props, const QString &name, bool inside);
    void removeLayer(const QString &uid);
    void duplicateLayer(const QString &uid);
    void moveLayer(const QString &uid, int delta); // +1 = up (towards top)

private:
    void updateButtons();
    QTreeWidgetItem *itemFor(const QString &uid) const;

    QTreeWidget *m_tree = nullptr;
    QToolButton *m_add = nullptr;
    QToolButton *m_addInside = nullptr;
    QToolButton *m_remove = nullptr;
    QToolButton *m_dup = nullptr;
    QToolButton *m_up = nullptr;
    QToolButton *m_down = nullptr;
    QString m_selected;
    const bars::CardTemplate *m_card = nullptr;
    bool m_updating = false;
};
