#pragma once

#include "core/popup_page.h"
#include "core/settings_form.h"

#include <QByteArray>
#include <QList>

#include <functional>

class QApplication;
class QLabel;
class QListWidget;
class QStackedWidget;
class QToolButton;

namespace ui {

/// A section a module adds to the settings.
struct SettingsTab {
    /// Name on the command line.
    QByteArray id;
    /// Returns the translated title; called once the translation is installed.
    std::function<QString()> title;
    /// Fills the form from the stored preferences.
    std::function<void(SettingsForm &)> build;
    /// Name of the glyph shown beside the title.
    QString icon;
    /// A hidden section is not listed; its id is still accepted and changes nothing.
    bool hidden = false;
};

/// The settings of all modules as the content of a popup card: a list of sections at the left,
/// the chosen one beside it.
class SettingsPage : public popup::Page {
    Q_OBJECT

public:
    /// Builds the page from the sections.
    SettingsPage(QApplication &app, QList<SettingsTab> tabs, QWidget *parent = nullptr);
    /// Switches to the section with the id; an unknown id keeps the current one.
    void open(const QByteArray &id);
    /// Asks for a card of a fixed size, so it does not jump between sections.
    QSize sizeHint() const override;

private:
    /// Applies the theme and the language and rebuilds every form from the stored preferences.
    void build();

    QApplication &m_app;
    QList<SettingsTab> m_tabs;
    QLabel *m_title;
    QToolButton *m_close;
    QListWidget *m_sections;
    QStackedWidget *m_pages;
};

/// Runs `waybar-menus settings [id]`: opens the card on that section, or switches the open one to
/// it. Returns the exit status; 2 means no section has the id.
int runSettings(int argc, char **argv, const QByteArray &id, const QList<SettingsTab> &tabs);

}  // namespace ui
