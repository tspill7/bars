#include "theme.h"

#include <algorithm>
#include <cmath>
#include <QApplication>
#include <QPalette>
#include <QStyleFactory>

void applyBarsTheme(QApplication &app)
{
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QPalette p;
    const QColor window(0x1d, 0x21, 0x27);
    const QColor base(0x15, 0x18, 0x1d);
    const QColor alt(0x22, 0x27, 0x2e);
    const QColor text(0xdd, 0xe2, 0xe8);
    const QColor dim(0x7d, 0x86, 0x92);
    const QColor accent(0xff, 0xb0, 0x00);
    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, alt);
    p.setColor(QPalette::ToolTipBase, QColor(0x2a, 0x30, 0x38));
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, QColor(0x2a, 0x30, 0x38));
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, Qt::white);
    p.setColor(QPalette::Highlight, accent);
    p.setColor(QPalette::HighlightedText, QColor(0x10, 0x10, 0x10));
    p.setColor(QPalette::Link, accent);
    p.setColor(QPalette::PlaceholderText, dim);
    p.setColor(QPalette::Disabled, QPalette::Text, dim);
    p.setColor(QPalette::Disabled, QPalette::ButtonText, dim);
    p.setColor(QPalette::Disabled, QPalette::WindowText, dim);
    app.setPalette(p);
    app.setStyleSheet(QStringLiteral(
        "QToolTip { border: 1px solid #3a424d; padding: 4px; }"
        "QDockWidget::title { background: #191c21; padding: 6px 8px; font-weight: 600; }"
        "QDockWidget { titlebar-close-icon: none; }"
        "QToolBar { background: #191c21; border: none; spacing: 4px; padding: 4px; }"
        "QToolButton { padding: 4px 8px; border-radius: 4px; }"
        "QToolButton:hover { background: #2c333c; }"
        "QToolButton:checked { background: #3a3220; color: #ffb000; }"
        "QToolButton#goLive { background: #7a1f1f; color: white; font-weight: 600; }"
        "QToolButton#goLive:hover { background: #932626; }"
        "QToolButton#goLive:checked { background: #c62828; color: white; }"
        "QGroupBox { border: 1px solid #2d333b; border-radius: 6px; margin-top: 14px; padding-top: 6px; }"
        "QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 4px; color: #8a93a0; }"
        "QTreeWidget, QListWidget, QTableWidget { border: none; }"
        "QTreeWidget::item { padding: 3px 0; }"
        "QLabel#warningBar { background: #4a3a10; color: #ffd27a; padding: 6px 10px; border-top: 1px solid #6b5418; }"
        "QLabel#hint { color: #8a93a0; }"
        "QStatusBar { background: #191c21; }"
        "QStatusBar QLabel { font-family: monospace; }"));
}
