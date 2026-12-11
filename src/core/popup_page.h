#pragma once

#include <QWidget>

namespace popup {

/// The main page a module shows in the popup.
class Page : public QWidget {
    Q_OBJECT

public:
    using QWidget::QWidget;

    /// Whether a press outside the card must be ignored, because closing would abort something.
    virtual bool holdsOutsideClick() const { return false; }
    /// Closes the innermost thing the page has open. Returns false if there is none, and Escape
    /// then closes the popup.
    virtual bool handleEscape() { return false; }

signals:
    /// The settings page was asked for.
    void settingsRequested();
    /// The popup should close.
    void closeRequested();
    /// A setting that decides the place of the card may have changed.
    void placementChanged();
};

}  // namespace popup
