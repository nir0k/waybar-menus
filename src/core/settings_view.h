#pragma once

#include "core/widgets.h"

#include <QStringList>
#include <QWidget>

#include <functional>

class QVBoxLayout;

namespace popup {

/// The settings page of the popup: a section shared by all modules and one per module. Every
/// choice is saved at once.
class SettingsView : public QWidget {
    Q_OBJECT

public:
    /// Builds the header and the shared section from the stored appearance.
    explicit SettingsView(const ui::Roles &roles, QWidget *parent = nullptr);
    /// Appends a titled section and returns the layout its rows go into.
    QVBoxLayout *addSection(const QString &title);
    /// Adds a labelled drop-down to a section. `assign` stores the chosen index; the page then
    /// reports the change.
    ui::Dropdown *addChoice(QVBoxLayout *section, const QString &name, const QStringList &items, int current,
                            std::function<void(int)> assign);
    /// Adds an explaining line under the previous row.
    void addNote(QVBoxLayout *section, const QString &text);

signals:
    /// The back button was pressed.
    void backRequested();
    /// The popup should close.
    void closeRequested();
    /// A preference was saved.
    void preferencesChanged();

private:
    ui::Roles m_roles;
};

}  // namespace popup
