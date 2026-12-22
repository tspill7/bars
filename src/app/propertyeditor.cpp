#include "propertyeditor.h"

#include "imagecache.h"
#include "tokens.h"

#include <algorithm>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QSettings>
#include <QSlider>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>

using namespace bars;

static QIcon swatch(const QColor &c)
{
    QPixmap pm(14, 14);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setPen(QColor(0x55, 0x5d, 0x68));
    p.setBrush(c);
    p.drawRect(0, 0, 13, 13);
    return QIcon(pm);
}

PropertyEditor::PropertyEditor(QWidget *parent)
    : QWidget(parent)
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(8, 8, 8, 8);
    m_layout->setSpacing(6);
    m_layout->addStretch(1);
}

void PropertyEditor::setHeaderWidget(QWidget *w)
{
    if (m_header && m_header != w)
        m_header->deleteLater();
    m_header = w;
    if (w)
        m_layout->insertWidget(0, w);
}

void PropertyEditor::clear()
{
    if (m_body) {
        m_body->deleteLater();
        m_body = nullptr;
    }
    m_rows.clear();
}

void PropertyEditor::setSchema(const Schema &schema, const QVariantMap &values, const BrandKit *brand, int skill)
{
    clear();
    m_values = withDefaults(schema, values);
    m_brand = brand;
    m_skill = skill;
    m_updating = true;

    m_body = new QWidget(this);
    auto *bodyLayout = new QVBoxLayout(m_body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(4);

    QHash<QString, QFormLayout *> groups;
    QStringList groupOrder;
    QFormLayout *ungrouped = nullptr;
    for (const PropDef &def : schema) {
        if (def.level > skill)
            continue;
        QFormLayout *form = nullptr;
        if (def.group.isEmpty()) {
            if (!ungrouped) {
                auto *w = new QWidget(m_body);
                ungrouped = new QFormLayout(w);
                ungrouped->setContentsMargins(0, 0, 0, 0);
                ungrouped->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
                bodyLayout->addWidget(w);
            }
            form = ungrouped;
        } else {
            form = groups.value(def.group);
            if (!form) {
                auto *box = new QGroupBox(def.group, m_body);
                form = new QFormLayout(box);
                form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
                form->setContentsMargins(8, 10, 8, 8);
                groups.insert(def.group, form);
                groupOrder << def.group;
                bodyLayout->addWidget(box);
            }
        }
        Row row;
        row.def = def;
        QWidget *editor = makeEditor(def, row);
        auto *label = new QLabel(def.type == PropType::Bool ? QString() : def.label + QLatin1Char(':'));
        if (!def.help.isEmpty()) {
            label->setToolTip(def.help);
            editor->setToolTip(def.help);
        }
        form->addRow(label, editor);
        // Track label + editor so visibility can be toggled together.
        row.container = editor;
        editor->setProperty("barsLabel", QVariant::fromValue<QObject *>(label));
        row.set(m_values.value(def.key));
        m_rows.push_back(row);
    }
    m_layout->insertWidget(m_header ? 1 : 0, m_body);
    m_updating = false;
    refreshVisibility();
}

void PropertyEditor::updateValues(const QVariantMap &values)
{
    m_updating = true;
    for (auto it = values.begin(); it != values.end(); ++it) {
        m_values[it.key()] = it.value();
        for (Row &r : m_rows)
            if (r.def.key == it.key())
                r.set(it.value());
    }
    m_updating = false;
    refreshVisibility();
}

void PropertyEditor::emitChange(const QString &key, const QVariant &v)
{
    if (m_updating)
        return;
    m_values[key] = v;
    refreshVisibility();
    emit valueChanged(key, v);
}

void PropertyEditor::refreshVisibility()
{
    for (Row &r : m_rows) {
        const bool vis = isPropVisible(r.def, m_values);
        r.container->setVisible(vis);
        if (auto *l = qobject_cast<QWidget *>(r.container->property("barsLabel").value<QObject *>()))
            l->setVisible(vis);
    }
}

QWidget *PropertyEditor::makeEditor(const PropDef &def, Row &row)
{
    const QString key = def.key;
    switch (def.type) {
    case PropType::Number:
    case PropType::Int: {
        auto *w = new QWidget;
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        auto *slider = new QSlider(Qt::Horizontal);
        slider->setRange(0, 1000);
        const bool isInt = def.type == PropType::Int;
        QAbstractSpinBox *spinBase = nullptr;
        QDoubleSpinBox *dspin = nullptr;
        QSpinBox *ispin = nullptr;
        const QString suffix = def.unit.isEmpty() ? QString() : QStringLiteral(" ") + def.unit;
        if (isInt) {
            ispin = new QSpinBox;
            ispin->setRange(int(def.min), int(def.max));
            ispin->setSuffix(suffix);
            ispin->setKeyboardTracking(false);
            spinBase = ispin;
        } else {
            dspin = new QDoubleSpinBox;
            dspin->setRange(def.min, def.max);
            dspin->setSingleStep(def.step);
            dspin->setDecimals(def.step >= 1 ? 0 : (def.step >= 0.1 ? 1 : 2));
            dspin->setSuffix(suffix);
            dspin->setKeyboardTracking(false);
            spinBase = dspin;
        }
        spinBase->setMinimumWidth(92);
        h->addWidget(slider, 1);
        h->addWidget(spinBase);
        auto toSlider = [def](double v) { return int(std::lround((v - def.min) / (def.max - def.min) * 1000.0)); };
        auto fromSlider = [def, isInt](int s) {
            double v = def.min + (def.max - def.min) * s / 1000.0;
            if (isInt) return double(std::lround(v));
            const double step = def.step > 0 ? def.step : 0.01;
            return std::round(v / step) * step;
        };
        row.set = [=](const QVariant &v) {
            const double d = v.toDouble();
            QSignalBlocker b1(slider);
            slider->setValue(toSlider(d));
            if (ispin) { QSignalBlocker b(ispin); ispin->setValue(int(std::lround(d))); }
            if (dspin) { QSignalBlocker b(dspin); dspin->setValue(d); }
        };
        connect(slider, &QSlider::valueChanged, this, [=](int s) {
            const double v = fromSlider(s);
            if (ispin) { QSignalBlocker b(ispin); ispin->setValue(int(v)); }
            if (dspin) { QSignalBlocker b(dspin); dspin->setValue(v); }
            emitChange(key, isInt ? QVariant(int(v)) : QVariant(v));
        });
        if (ispin)
            connect(ispin, qOverload<int>(&QSpinBox::valueChanged), this, [=](int v) {
                QSignalBlocker b(slider);
                slider->setValue(toSlider(v));
                emitChange(key, v);
            });
        if (dspin)
            connect(dspin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [=](double v) {
                QSignalBlocker b(slider);
                slider->setValue(toSlider(v));
                emitChange(key, v);
            });
        return w;
    }
    case PropType::Bool: {
        auto *cb = new QCheckBox(def.label);
        row.set = [cb](const QVariant &v) { QSignalBlocker b(cb); cb->setChecked(v.toBool()); };
        connect(cb, &QCheckBox::toggled, this, [=](bool on) { emitChange(key, on); });
        return cb;
    }
    case PropType::Enum: {
        auto *combo = new QComboBox;
        for (int i = 0; i < def.options.size(); ++i)
            combo->addItem(def.optionLabels.value(i, def.options[i]), def.options[i]);
        row.set = [combo](const QVariant &v) {
            QSignalBlocker b(combo);
            const int i = combo->findData(v.toString());
            combo->setCurrentIndex(std::max(0, i));
        };
        connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [=](int) { emitChange(key, combo->currentData().toString()); });
        return combo;
    }
    case PropType::Color: {
        auto *combo = new QComboBox;
        const QStringList slotIds = BrandKit::colorSlots();
        const QStringList labels = BrandKit::colorSlotLabels();
        auto rebuild = [=](const QString &current) {
            QSignalBlocker b(combo);
            combo->clear();
            for (int i = 0; i < slotIds.size(); ++i) {
                const QColor c = m_brand ? m_brand->color(slotIds[i]) : QColor(Qt::gray);
                combo->addItem(swatch(c), QStringLiteral("Brand: %1").arg(labels[i]), QStringLiteral("brand:") + slotIds[i]);
            }
            combo->insertSeparator(combo->count());
            for (const auto &[name, hex] : std::initializer_list<std::pair<const char *, const char *>>{
                     {"White 100%", "#ffffff"}, {"Grey 75%", "#bfbfbf"}, {"Grey 50%", "#808080"}, {"Black", "#000000"}})
                combo->addItem(swatch(QColor(QLatin1String(hex))), QLatin1String(name), QLatin1String(hex));
            if (!current.startsWith(QLatin1String("brand:")) && combo->findData(current) < 0 && QColor(current).isValid())
                combo->addItem(swatch(QColor(current)), QStringLiteral("Custom %1").arg(current), current);
            combo->addItem(QStringLiteral("Custom colour…"), QStringLiteral("__pick__"));
            combo->setCurrentIndex(std::max(0, combo->findData(current)));
        };
        row.set = [=](const QVariant &v) { rebuild(v.toString()); };
        connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this, [=](int) {
            QString v = combo->currentData().toString();
            if (v == QLatin1String("__pick__")) {
                const QColor start(m_values.value(key).toString().startsWith(QLatin1String("brand:")) ? QStringLiteral("#ffffff")
                                                                                                     : m_values.value(key).toString());
                const QColor c = QColorDialog::getColor(start.isValid() ? start : Qt::white, this, def.label);
                v = c.isValid() ? c.name() : m_values.value(key).toString();
                rebuild(v);
            }
            emitChange(key, v);
        });
        return combo;
    }
    case PropType::Text: {
        auto *w = new QWidget;
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        auto *tokens = new QToolButton;
        tokens->setText(QStringLiteral("{ }"));
        tokens->setToolTip(QStringLiteral("Insert a token: text that is filled in automatically"));
        tokens->setPopupMode(QToolButton::InstantPopup);
        auto *menu = new QMenu(tokens);
        tokens->setMenu(menu);
        if (def.multiline) {
            auto *edit = new QPlainTextEdit;
            edit->setTabChangesFocus(true);
            edit->setFixedHeight(58);
            h->addWidget(edit, 1);
            row.set = [edit](const QVariant &v) {
                if (edit->toPlainText() == v.toString()) return;
                QSignalBlocker b(edit);
                edit->setPlainText(v.toString());
            };
            connect(edit, &QPlainTextEdit::textChanged, this, [=] { emitChange(key, edit->toPlainText()); });
            for (const TokenInfo &t : availableTokens()) {
                QAction *a = menu->addAction(QStringLiteral("%1   %2").arg(t.token, t.description));
                connect(a, &QAction::triggered, edit, [edit, t] { edit->insertPlainText(t.token); });
            }
        } else {
            auto *edit = new QLineEdit;
            h->addWidget(edit, 1);
            row.set = [edit](const QVariant &v) {
                if (edit->text() == v.toString()) return;
                QSignalBlocker b(edit);
                edit->setText(v.toString());
            };
            connect(edit, &QLineEdit::textEdited, this, [=](const QString &s) { emitChange(key, s); });
            for (const TokenInfo &t : availableTokens()) {
                QAction *a = menu->addAction(QStringLiteral("%1   %2").arg(t.token, t.description));
                connect(a, &QAction::triggered, edit, [=] {
                    edit->insert(t.token);
                    emitChange(key, edit->text());
                });
            }
        }
        h->addWidget(tokens, 0, Qt::AlignTop);
        return w;
    }
    case PropType::Font: {
        auto *combo = new QComboBox;
        combo->addItem(QStringLiteral("Brand font"), QStringLiteral("brand"));
        combo->insertSeparator(1);
        for (const QString &fam : QFontDatabase::families())
            combo->addItem(fam, fam);
        combo->setMaxVisibleItems(20);
        row.set = [combo](const QVariant &v) {
            QSignalBlocker b(combo);
            combo->setCurrentIndex(std::max(0, combo->findData(v.toString())));
        };
        connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this,
                [=](int) { emitChange(key, combo->currentData().toString()); });
        return combo;
    }
    case PropType::Image: {
        auto *combo = new QComboBox;
        auto rebuild = [=](const QString &current) {
            QSignalBlocker b(combo);
            combo->clear();
            combo->addItem(QStringLiteral("Brand logo"), QStringLiteral("brand:logo"));
            combo->addItem(QStringLiteral("Brand alternate logo"), QStringLiteral("brand:logoAlt"));
            combo->addItem(QStringLiteral("Bars logo (built-in)"), QStringLiteral("builtin:bars"));
            if (!current.startsWith(QLatin1String("brand:")) && current != QLatin1String("builtin:bars") && !current.isEmpty())
                combo->addItem(current.startsWith(QLatin1String("data:")) ? QStringLiteral("Embedded image") : current, current);
            combo->addItem(QStringLiteral("Choose file…"), QStringLiteral("__pick__"));
            combo->setCurrentIndex(std::max(0, combo->findData(current)));
        };
        row.set = [=](const QVariant &v) { rebuild(v.toString()); };
        connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this, [=](int) {
            QString v = combo->currentData().toString();
            if (v == QLatin1String("__pick__")) {
                QSettings s;
                const QString file = QFileDialog::getOpenFileName(this, QStringLiteral("Choose image"),
                                                                  s.value(QStringLiteral("lastImageDir")).toString(),
                                                                  QStringLiteral("Images (*.png *.svg *.jpg *.jpeg *.webp)"));
                if (file.isEmpty()) {
                    rebuild(m_values.value(key).toString());
                    return;
                }
                s.setValue(QStringLiteral("lastImageDir"), QFileInfo(file).absolutePath());
                QString err;
                v = ImageCache::toDataUri(file, &err);
                if (v.isEmpty()) {
                    QMessageBox::warning(this, QStringLiteral("Image"), err);
                    rebuild(m_values.value(key).toString());
                    return;
                }
                rebuild(v);
            }
            emitChange(key, v);
        });
        return combo;
    }
    }
    return new QWidget;
}
