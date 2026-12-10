#pragma once

#include "core/settings_form.h"

#include <QByteArray>
#include <QList>

#include <functional>

class QApplication;
class QStackedWidget;
class QTabBar;

namespace ui {

/// What a module adds to the settings window.
struct SettingsTab {
    /// Name on the command line.
    QByteArray id;
    /// Returns the translated title; called once the translation is installed.
    std::function<QString()> title;
    /// Fills the form from the stored preferences.
    std::function<void(SettingsForm &)> build;
};

/// The settings of all modules, one tab each.
class SettingsWindow : public QWidget {
    Q_OBJECT

public:
    /// Builds the window from the tabs.
    SettingsWindow(QApplication &app, QList<SettingsTab> tabs);
    /// Switches to the tab with the id; an unknown id keeps the current one.
    void open(const QByteArray &id);

protected:
    /// Closes on Escape, as the sound devices window does.
    void keyPressEvent(QKeyEvent *event) override;

private:
    /// Applies the theme and rebuilds every form from the stored preferences.
    void build();

    QApplication &m_app;
    QList<SettingsTab> m_tabs;
    QTabBar *m_bar;
    QStackedWidget *m_pages;
};

/// Runs `waybar-menus settings [id]`: opens the window on that tab, or switches the open one to
/// it and focuses it. Returns the exit status; 2 means no tab has the id.
int runSettings(int argc, char **argv, const QByteArray &id, const QList<SettingsTab> &tabs);

}  // namespace ui
