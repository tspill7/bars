#pragma once

#include <QHash>
#include <QString>
#include <QVector>

// Built-in explanations (resources/explain.json): every pattern region, layer type and
// signal setting has a beginner and an engineer explanation.
struct ExplainEntry {
    QString key;
    QString title;
    QString basic;
    QString engineer;
    QString lookFor;
    QString standard;
    bool isNull() const { return title.isEmpty(); }
};

class ExplainLibrary
{
public:
    static ExplainLibrary &instance();
    ExplainEntry entry(const QString &key) const;
    const QVector<ExplainEntry> &glossary() const { return m_glossary; }
    // Rich-text rendering for a skill level (0 basic, 1 operator, 2 engineer).
    static QString toHtml(const ExplainEntry &e, int skill, const QString &subtitle = QString());

private:
    ExplainLibrary();
    QHash<QString, ExplainEntry> m_entries;
    QVector<ExplainEntry> m_glossary;
};
