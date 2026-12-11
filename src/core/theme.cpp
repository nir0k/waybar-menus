#include "core/theme.h"

#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QFont>
#include <QPalette>
#include <QStyleHints>

namespace ui {
namespace {

// Medium interface size.
constexpr int kRootPixels = 14;

/// Reports whether the desktop asks for a dark scheme; dark when it does not say.
bool desktopPrefersDark()
{
    auto call = QDBusMessage::createMethodCall("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
                                               "org.freedesktop.portal.Settings", "ReadOne");
    call << QStringLiteral("org.freedesktop.appearance") << QStringLiteral("color-scheme");
    const QDBusMessage reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 300);
    if (reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty()) {
        const uint value = reply.arguments().constFirst().value<QDBusVariant>().variant().toUInt();
        if (value != 0)
            return value == 1;
    }
    return QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light;
}

}  // namespace

/// Returns the size of one rem in pixels.
int rem(double factor)
{
    return qRound(kRootPixels * factor);
}

/// Returns the palette with the id; an unknown id gives the default palette.
const Palette &palette(const QString &id)
{
    for (const Palette &candidate : kPalettes) {
        if (id == QLatin1String(candidate.id))
            return candidate;
    }
    return kPalettes.front();
}

/// Resolves the palette and the mode against the desktop's colour scheme and returns the roles.
Roles roles(const settings::Appearance &appearance)
{
    const Palette &chosen = palette(appearance.palette);
    bool dark = appearance.theme == settings::ThemeMode::Dark
                || (appearance.theme == settings::ThemeMode::System && desktopPrefersDark());
    if (!chosen.light || !chosen.dark)
        dark = chosen.dark.has_value();
    const PaletteRoles &r = dark ? *chosen.dark : *chosen.light;
    const auto color = [](unsigned rgb) { return QColor::fromRgb(rgb); };
    return {dark,
            color(r.primary),
            color(r.onPrimary),
            color(r.primaryContainer),
            color(r.background),
            color(r.surface),
            color(r.surfaceContainerHighest),
            color(r.outline),
            color(r.outlineVariant),
            color(r.onSurface),
            color(r.onSurfaceVariant)};
}

/// Applies the font size, palette and style sheet generated from the roles to the application.
void applyTheme(QApplication &app, const Roles &r)
{
    app.setStyle(QStringLiteral("Fusion"));
    QFont font = app.font();
    font.setPixelSize(rem());
    app.setFont(font);

    QPalette palette;
    palette.setColor(QPalette::Window, r.background);
    palette.setColor(QPalette::WindowText, r.onSurface);
    palette.setColor(QPalette::Base, r.surface);
    palette.setColor(QPalette::Text, r.onSurface);
    palette.setColor(QPalette::Button, r.surface);
    palette.setColor(QPalette::ButtonText, r.onSurface);
    palette.setColor(QPalette::Highlight, r.primary);
    palette.setColor(QPalette::HighlightedText, r.onPrimary);
    palette.setColor(QPalette::ToolTipBase, r.background);
    palette.setColor(QPalette::ToolTipText, r.onSurface);
    app.setPalette(palette);

    QString sheet = QStringLiteral(R"(
QFrame#card { background: %background; border: 1px solid %outline; border-radius: 12px; }
QFrame[section="true"] { background: %surface; border: 1px solid %outlineVariant; border-radius: 12px; }
QLabel { color: %onSurface; background: transparent; }
QLabel[textRole="section"] { font-size: %sectionpx; font-weight: 600; }
QLabel[textRole="muted"] { color: %muted; font-size: %mutedpx; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 6px; padding: 4px; color: %onSurface; }
QToolButton:hover { background: %raised; }
QToolButton:focus { border-color: %primary; }
QPushButton { outline: none; background: %surface; color: %onSurface; border: 1px solid %outline; border-radius: 6px; padding: 6px 12px; }
QPushButton:hover { background: %raised; }
QPushButton:focus { border-color: %primary; }
QPushButton:disabled { color: %muted; border-color: %outlineVariant; background: %surface; }
QPushButton#disclosure { background: transparent; border: 1px solid transparent; text-align: left; font-weight: 600; padding: 6px 4px; }
QPushButton#disclosure:hover { background: %raised; }
QPushButton#disclosure:focus { border-color: %primary; }
QToolButton { outline: none; }
QComboBox { background: %surface; color: %onSurface; border: 1px solid %outline; border-radius: 6px; padding: 5px 8px; }
QComboBox:focus { border-color: %primary; }
QComboBox:disabled { color: %muted; border-color: %outlineVariant; }
QComboBox::drop-down { border: none; width: 24px; }
QComboBox::down-arrow { image: none; }
QComboBox QAbstractItemView { background: %background; color: %onSurface; border: 1px solid %outline; selection-background-color: %container; selection-color: %onSurface; outline: none; padding: 4px; }
QComboBox QAbstractItemView::item { padding: 4px 8px; border-radius: 4px; }
QComboBox QAbstractItemView::item:selected { background: %container; color: %onSurface; }
QComboBox QAbstractItemView::item:disabled { color: %muted; }
QSlider { min-height: 22px; background: transparent; }
QSlider::groove:horizontal { height: 4px; border-radius: 2px; background: %outline; }
QSlider::sub-page:horizontal { height: 4px; border-radius: 2px; background: %primary; }
QSlider::handle:horizontal { width: 10px; height: 10px; margin: -5px 0; border: 2px solid %primary; border-radius: 7px; background: %primary; }
QSlider::handle:horizontal:focus { border-color: %onSurface; }
QSlider::sub-page:horizontal:disabled { background: %outline; }
QSlider::handle:horizontal:disabled { background: %outline; border-color: %outline; }
QToolButton[mute] { min-width: 24px; max-width: 24px; min-height: 24px; max-height: 24px; padding: 2px; border: 2px solid transparent; border-radius: 8px; }
QToolButton[mute="off"] { background: %container; }
QToolButton[mute="on"] { background: %surface; border-color: %outline; }
QToolButton[mute]:hover { background: %raised; border-color: %primary; }
QToolButton[mute]:focus { border-color: %onSurface; }
QScrollArea, QScrollArea > QWidget > QWidget { background: transparent; border: none; }
QScrollArea > QWidget > QWidget > QWidget { background: transparent; }
QListWidget#sections { background: %surface; color: %muted; border: 1px solid %outlineVariant; border-radius: 12px; outline: none; padding: 8px 3px; font-weight: 600; }
QListWidget#sections::item { border: 1px solid transparent; border-radius: 8px; padding: 0 4px; margin: 1px 0; }
QListWidget#sections::item:hover { background: %raised; color: %onSurface; }
QListWidget#sections::item:selected { background: %container; color: %onSurface; }
QListWidget#sections::item:selected:focus { border-color: %primary; }
QTabBar { background: transparent; outline: 0; }
QTabBar::tab { background: transparent; color: %muted; font-weight: 600; border: none; border-bottom: 2px solid transparent; padding: 8px 12px; }
QTabBar::tab:hover { background: %raised; color: %onSurface; }
QTabBar::tab:selected { color: %onSurface; border-bottom-color: %primary; }
QTabBar::tab:focus { background: %container; }
QFrame[dim="true"] { background: transparent; border-style: dashed; }
QFrame[dim="true"] QLabel { color: %muted; }
QFrame[dim="true"] QSlider::sub-page:horizontal { background: %outline; }
QFrame[dim="true"] QSlider::handle:horizontal { background: %outline; border-color: %outline; }
QFrame[dim="true"] QSlider::handle:horizontal:focus { border-color: %onSurface; }
QSlider[muted="true"]::sub-page:horizontal { background: %outline; }
QSlider[muted="true"]::handle:horizontal { background: %outline; border-color: %outline; }
QSlider[muted="true"]::handle:horizontal:focus { border-color: %onSurface; }
QFrame[dim="true"] QPushButton, QFrame[dim="true"] QComboBox { background: transparent; color: %muted; border-color: %outlineVariant; }
QFrame[dim="true"] QPushButton:focus, QFrame[dim="true"] QComboBox:focus { border-color: %primary; }
QFrame[dim="true"] QToolButton[mute] { background: transparent; border-color: %outlineVariant; }
QFrame[dim="true"] QToolButton[mute]:focus { border-color: %onSurface; }
QLineEdit { background: %surface; color: %onSurface; border: 1px solid %outline; border-radius: 6px; padding: 4px 8px; }
QLineEdit:focus { border-color: %primary; }
QAbstractItemView#completions { background: %background; color: %onSurface; border: 1px solid %outline; selection-background-color: %container; selection-color: %onSurface; outline: none; }
QCheckBox { spacing: 6px; }
QCheckBox::indicator { width: 12px; height: 12px; border: 2px solid %outline; border-radius: 4px; background: %surface; }
QCheckBox::indicator:checked { border-color: %primary; background: %primary; }
QCheckBox::indicator:focus { border-color: %onSurface; }
QCheckBox::indicator:checked:disabled { border-color: %outline; background: %outline; }
QScrollBar:vertical { background: transparent; width: 8px; margin: 0; }
QScrollBar::handle:vertical { background: %outline; border-radius: 4px; min-height: 24px; }
QScrollBar:horizontal { background: transparent; height: 8px; margin: 0; }
QScrollBar::handle:horizontal { background: %outline; border-radius: 4px; min-width: 24px; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
)");
    const std::pair<const char *, QString> values[] = {
        {"%mutedpx", QString::number(rem(0.92)) + "px"},
        {"%background", r.background.name()},     {"%surface", r.surface.name()},
        {"%outlineVariant", r.outlineVariant.name()}, {"%outline", r.outline.name()},
        {"%onSurface", r.onSurface.name()},       {"%muted", r.onSurfaceVariant.name()},
        {"%primary", r.primary.name()},           {"%raised", r.raised.name()},
        {"%container", r.primaryContainer.name()}, {"%sectionpx", QString::number(rem(1.15)) + "px"},
    };
    // A longer name is listed before its prefix ("%mutedpx" before "%muted") so it is replaced first.
    for (const auto &[key, value] : values)
        sheet.replace(QLatin1String(key), value);
    app.setStyleSheet(sheet);
}

}  // namespace ui
