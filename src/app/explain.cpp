#include "explain.h"

#include <algorithm>
#include <cmath>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

static ExplainEntry fromJson(const QString &key, const QJsonObject &o)
{
    ExplainEntry e;
    e.key = key;
    e.title = o.value(QStringLiteral("title")).toString();
    e.basic = o.value(QStringLiteral("basic")).toString();
    e.engineer = o.value(QStringLiteral("engineer")).toString();
    e.lookFor = o.value(QStringLiteral("lookFor")).toString();
    e.standard = o.value(QStringLiteral("standard")).toString();
    return e;
}

ExplainLibrary &ExplainLibrary::instance()
{
    static ExplainLibrary lib;
    return lib;
}

ExplainLibrary::ExplainLibrary()
{
    QFile f(QStringLiteral(":/bars/explain.json"));
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    const QJsonObject entries = root.value(QStringLiteral("entries")).toObject();
    for (auto it = entries.begin(); it != entries.end(); ++it)
        m_entries.insert(it.key(), fromJson(it.key(), it.value().toObject()));
    for (const QJsonValue &v : root.value(QStringLiteral("glossary")).toArray()) {
        const QJsonObject o = v.toObject();
        m_glossary.push_back(fromJson(o.value(QStringLiteral("title")).toString(), o));
    }
}

ExplainEntry ExplainLibrary::entry(const QString &key) const { return m_entries.value(key); }

QString ExplainLibrary::toHtml(const ExplainEntry &e, int skill, const QString &subtitle)
{
    if (e.isNull())
        return QStringLiteral("<p style='color:#8a93a0'>No explanation for this item yet.</p>");
    QString h = QStringLiteral("<h3 style='margin:0 0 2px 0'>%1</h3>").arg(e.title.toHtmlEscaped());
    if (!subtitle.isEmpty() && subtitle != e.title)
        h += QStringLiteral("<div style='color:#ffb000;margin-bottom:6px'>%1</div>").arg(subtitle.toHtmlEscaped());
    const QString body = (skill >= 2 && !e.engineer.isEmpty()) ? e.engineer : e.basic;
    h += QStringLiteral("<p style='margin-top:6px'>%1</p>").arg(body.toHtmlEscaped());
    if (skill == 1 && !e.engineer.isEmpty())
        h += QStringLiteral("<p style='color:#a9b2bf'><b>More detail:</b> %1</p>").arg(e.engineer.toHtmlEscaped());
    if (!e.lookFor.isEmpty())
        h += QStringLiteral("<p><b>What to look for:</b> %1</p>").arg(e.lookFor.toHtmlEscaped());
    if (skill >= 1 && !e.standard.isEmpty())
        h += QStringLiteral("<p style='color:#8a93a0'><i>Reference: %1</i></p>").arg(e.standard.toHtmlEscaped());
    return h;
}
