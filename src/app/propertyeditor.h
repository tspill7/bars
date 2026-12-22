#pragma once

#include "brandkit.h"
#include "properties.h"

#include <QHash>
#include <QPointer>
#include <QWidget>
#include <functional>

class QVBoxLayout;
class QLabel;

// Builds editing controls automatically from a property schema. Shows only the properties
// suited to the current skill level, and hides ones that don't apply (visibleIf).
class PropertyEditor : public QWidget
{
    Q_OBJECT
public:
    explicit PropertyEditor(QWidget *parent = nullptr);

    void setSchema(const bars::Schema &schema, const QVariantMap &values, const bars::BrandKit *brand, int skill);
    void updateValues(const QVariantMap &values);
    void clear();
    void setHeaderWidget(QWidget *w); // optional widget shown above the properties

signals:
    void valueChanged(const QString &key, const QVariant &value);

private:
    struct Row {
        bars::PropDef def;
        QWidget *container = nullptr; // label + editor, hidden together
        std::function<void(const QVariant &)> set;
    };
    QWidget *makeEditor(const bars::PropDef &def, Row &row);
    void emitChange(const QString &key, const QVariant &v);
    void refreshVisibility();

    QVBoxLayout *m_layout = nullptr;
    QWidget *m_body = nullptr;
    QPointer<QWidget> m_header;
    QVector<Row> m_rows;
    QVariantMap m_values;
    const bars::BrandKit *m_brand = nullptr;
    int m_skill = 0;
    bool m_updating = false;
};
