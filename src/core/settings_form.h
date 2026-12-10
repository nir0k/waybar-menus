#pragma once

#include "core/widgets.h"

#include <QStringList>
#include <QWidget>

#include <functional>

class QVBoxLayout;

namespace ui {

/// The content of one tab of the settings window: cards with labelled choices. Every choice is
/// saved at once.
class SettingsForm : public QWidget {
    Q_OBJECT

public:
    /// Creates an empty form.
    explicit SettingsForm(const Roles &roles, QWidget *parent = nullptr);
    /// Appends a card and returns the layout its rows go into; an empty title adds no heading.
    QVBoxLayout *addSection(const QString &title = {});
    /// Adds a labelled drop-down to a section. `assign` stores the chosen index; the form then
    /// reports the change.
    Dropdown *addChoice(QVBoxLayout *section, const QString &name, const QStringList &items, int current,
                        std::function<void(int)> assign);
    /// Returns the colours of the form, for rows a module builds itself.
    const Roles &roles() const { return m_roles; }
    /// Adds an explaining line under the previous row.
    void addNote(QVBoxLayout *section, const QString &text);

signals:
    /// A preference was saved.
    void preferencesChanged();

private:
    Roles m_roles;
};

/// Adds the appearance shared by all modules.
void addGeneralSettings(SettingsForm &form);

}  // namespace ui
