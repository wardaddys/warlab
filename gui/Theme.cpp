#include "gui/Theme.h"

#include <QApplication>
#include <QFontDatabase>
#include <QPalette>
#include <QStyleFactory>

namespace wl::theme {

namespace {

QString resolveFamily(const QStringList &candidates, const QString &fallback)
{
    const QStringList families = QFontDatabase::families();
    for (const QString &c : candidates) {
        if (families.contains(c, Qt::CaseInsensitive))
            return c;
    }
    return fallback;
}

}

QFont uiFont(int pixelSize, QFont::Weight weight, bool display)
{
    static const QString ui =
        resolveFamily({QStringLiteral("Inter"), QStringLiteral("Noto Sans"),
                       QStringLiteral("DejaVu Sans")},
                      QStringLiteral("Sans Serif"));
    static const QString disp =
        resolveFamily({QStringLiteral("Inter Display"), QStringLiteral("Inter"),
                       QStringLiteral("Noto Sans")},
                      ui);

    QFont f(display ? disp : ui);
    f.setPixelSize(pixelSize);
    f.setWeight(weight);
    if (display)
        f.setLetterSpacing(QFont::AbsoluteSpacing, -0.3);
    return f;
}

QFont monoFont(int pixelSize)
{
    static const QString mono =
        resolveFamily({QStringLiteral("Fira Code"), QStringLiteral("JetBrains Mono"),
                       QStringLiteral("DejaVu Sans Mono")},
                      QStringLiteral("Monospace"));
    QFont f(mono);
    f.setPixelSize(pixelSize);
    f.setStyleHint(QFont::Monospace);
    return f;
}

void apply(QApplication &app)
{
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    QPalette p;
    p.setColor(QPalette::Window, bgBase());
    p.setColor(QPalette::WindowText, textPrimary());
    p.setColor(QPalette::Base, bgInset());
    p.setColor(QPalette::AlternateBase, bgCard());
    p.setColor(QPalette::Text, textPrimary());
    p.setColor(QPalette::Button, bgCard());
    p.setColor(QPalette::ButtonText, textPrimary());
    p.setColor(QPalette::BrightText, danger());
    p.setColor(QPalette::Highlight, accent());
    p.setColor(QPalette::HighlightedText, QColor(Qt::white));
    p.setColor(QPalette::ToolTipBase, bgElevated());
    p.setColor(QPalette::ToolTipText, textPrimary());
    p.setColor(QPalette::PlaceholderText, textTertiary());
    p.setColor(QPalette::Link, accent());
    p.setColor(QPalette::Disabled, QPalette::Text, textTertiary());
    p.setColor(QPalette::Disabled, QPalette::ButtonText, textTertiary());
    p.setColor(QPalette::Disabled, QPalette::WindowText, textTertiary());
    app.setPalette(p);

    app.setFont(uiFont(13));
    app.setStyleSheet(styleSheet());
}

QString styleSheet()
{
    return QStringLiteral(R"QSS(
QWidget {
    color: #F5F6F8;
    selection-background-color: rgba(34,211,238,0.35);
    selection-color: #FFFFFF;
}

QMainWindow, QDialog {
    background: #0A0B0D;
}

QToolTip {
    background: #101216;
    color: #F5F6F8;
    border: 1px solid rgba(255,255,255,0.12);
    border-radius: 8px;
    padding: 6px 8px;
}

QLineEdit, QPlainTextEdit, QTextEdit, QSpinBox, QDoubleSpinBox, QComboBox {
    background: #0D0F13;
    border: 1px solid rgba(255,255,255,0.10);
    border-radius: 8px;
    padding: 5px 9px;
    color: #F5F6F8;
}
QLineEdit:focus, QPlainTextEdit:focus, QTextEdit:focus,
QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus {
    border: 1px solid #22D3EE;
}
QLineEdit:disabled, QComboBox:disabled, QSpinBox:disabled {
    color: #6E7681;
}
QComboBox::drop-down {
    border: none;
    width: 18px;
}
QComboBox QAbstractItemView {
    background: #101216;
    border: 1px solid rgba(255,255,255,0.12);
    border-radius: 8px;
    padding: 4px;
    outline: none;
}
QComboBox QAbstractItemView::item {
    padding: 5px 8px;
    border-radius: 6px;
    min-height: 22px;
}
QComboBox QAbstractItemView::item:selected {
    background: rgba(34,211,238,0.22);
}

QPushButton {
    background: rgba(255,255,255,0.06);
    border: 1px solid rgba(255,255,255,0.10);
    border-radius: 8px;
    padding: 6px 14px;
    min-height: 20px;
    color: #F5F6F8;
}
QPushButton:hover  { background: rgba(255,255,255,0.10); }
QPushButton:pressed{ background: rgba(255,255,255,0.14); }
QPushButton:disabled {
    color: #6E7681;
    background: rgba(255,255,255,0.03);
    border-color: rgba(255,255,255,0.05);
}
QPushButton[accent="true"] {
    background: #22D3EE;
    border: 1px solid #22D3EE;
    color: #04181D;
    font-weight: 700;
}
QPushButton[accent="true"]:hover  { background: #4FE0F5; }
QPushButton[accent="true"]:pressed{ background: #13B9D4; }
QPushButton[danger="true"] {
    background: rgba(255,59,82,0.16);
    border: 1px solid rgba(255,59,82,0.55);
    color: #FF8A98;
}
QPushButton[danger="true"]:hover { background: rgba(255,59,82,0.26); }
QPushButton[ghost="true"] {
    background: transparent;
    border: 1px solid transparent;
    color: #A3AAB5;
}
QPushButton[ghost="true"]:hover { background: rgba(255,255,255,0.06); color: #F5F6F8; }

QTableView {
    background: #14171C;
    alternate-background-color: #14171C;
    border: 1px solid rgba(255,255,255,0.06);
    border-radius: 12px;
    gridline-color: transparent;
    selection-background-color: rgba(34,211,238,0.16);
    selection-color: #F5F6F8;
    outline: none;
}
QTableView::item {
    padding: 0 8px;
    border: none;
}
QHeaderView { background: transparent; }
QHeaderView::section {
    background: transparent;
    color: #6E7681;
    border: none;
    border-bottom: 1px solid rgba(255,255,255,0.06);
    padding: 7px 8px;
    font-size: 10px;
    font-weight: 600;
}
QTableCornerButton::section { background: transparent; border: none; }

QScrollBar:vertical {
    background: transparent;
    width: 10px;
    margin: 2px;
}
QScrollBar::handle:vertical {
    background: rgba(255,255,255,0.14);
    border-radius: 4px;
    min-height: 28px;
}
QScrollBar::handle:vertical:hover { background: rgba(255,255,255,0.24); }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }

QScrollBar:horizontal {
    background: transparent;
    height: 10px;
    margin: 2px;
}
QScrollBar::handle:horizontal {
    background: rgba(255,255,255,0.14);
    border-radius: 4px;
    min-width: 28px;
}
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: none; }

QSplitter::handle { background: transparent; }
QSplitter::handle:horizontal { width: 12px; }
QSplitter::handle:vertical { height: 12px; }

QMenu {
    background: #101216;
    border: 1px solid rgba(255,255,255,0.12);
    border-radius: 10px;
    padding: 6px;
}
QMenu::item {
    padding: 6px 22px 6px 10px;
    border-radius: 6px;
}
QMenu::item:selected { background: rgba(34,211,238,0.22); }
QMenu::separator {
    height: 1px;
    background: rgba(255,255,255,0.08);
    margin: 5px 8px;
}

QCheckBox { spacing: 8px; color: #A3AAB5; }
QCheckBox::indicator {
    width: 16px; height: 16px;
    border-radius: 5px;
    border: 1px solid rgba(255,255,255,0.22);
    background: #0D0F13;
}
QCheckBox::indicator:checked {
    background: #22D3EE;
    border: 1px solid #22D3EE;
}

QSlider::groove:horizontal {
    height: 4px;
    background: rgba(255,255,255,0.12);
    border-radius: 2px;
}
QSlider::sub-page:horizontal {
    background: #22D3EE;
    border-radius: 2px;
}
QSlider::handle:horizontal {
    width: 16px; height: 16px;
    margin: -6px 0;
    border-radius: 8px;
    background: #FFFFFF;
    border: none;
}

QLabel[role="title"]   { color: #F5F6F8; }
QLabel[role="label"]   { color: #6E7681; font-size: 10px; font-weight: 600; }
QLabel[role="muted"]   { color: #A3AAB5; }
QLabel[role="mono"]    { color: #A3AAB5; }
)QSS");
}

}
