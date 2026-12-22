#pragma once

#include "cardtemplate.h"

#include <QWidget>

class QTreeWidget;

// Ready-made cards plus the user's own saved cards.
class LibraryPanel : public QWidget
{
    Q_OBJECT
public:
    explicit LibraryPanel(QWidget *parent = nullptr);
    void refresh();
    static QString userCardsDir();
    static QStringList userCardFiles();
    // Save into My cards; returns the path or empty on failure.
    static QString saveToLibrary(const bars::CardTemplate &card, QString *error = nullptr);

signals:
    void cardChosen(const bars::CardTemplate &card, const QString &path);
    void saveCurrentRequested();

private:
    QTreeWidget *m_tree = nullptr;
};
