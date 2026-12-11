#pragma once

#include <QWidget>

namespace popup {

/// The main page a module shows in the popup.
class Page : public QWidget {
    Q_OBJECT

public:
    using QWidget::QWidget;

signals:
    /// The settings page was asked for.
    void settingsRequested();
    /// The popup should close.
    void closeRequested();
    /// A setting that decides the place of the card may have changed.
    void placementChanged();
};

}  // namespace popup
