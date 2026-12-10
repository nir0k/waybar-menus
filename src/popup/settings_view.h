#pragma once

#include "settings/settings.h"
#include "ui/widgets.h"

#include <QWidget>

namespace popup {

/// The settings page of the popup; every choice is saved at once.
class SettingsView : public QWidget {
    Q_OBJECT

public:
    /// Builds the page from the stored preferences.
    explicit SettingsView(const ui::Roles &roles, QWidget *parent = nullptr);

signals:
    /// The back button was pressed.
    void backRequested();
    /// The popup should close.
    void closeRequested();
    /// A preference was saved.
    void preferencesChanged();
};

}  // namespace popup
