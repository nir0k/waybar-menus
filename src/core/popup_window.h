#pragma once

#include "core/theme.h"

#include <QFrame>
#include <QMargins>
#include <QWidget>

#include <functional>

class QApplication;

namespace popup {

class Page;
class SettingsView;

/// What a module puts into the popup.
struct Content {
    /// Window title.
    QString title;
    /// Creates the main page.
    std::function<Page *(const ui::Roles &, QWidget *)> page;
    /// Adds the module's section to the settings page.
    std::function<void(SettingsView &)> settings;
    /// Width of the card in rem; a wide one shows the settings sections side by side.
    int width = 24;
};

/// A transparent layer surface over the whole output with the popup card on it: a press outside
/// the card or Escape closes it.
class PopupWindow : public QWidget {
    Q_OBJECT

public:
    /// Creates the surface on the focused output; show() maps it.
    PopupWindow(QApplication &app, Content content);

protected:
    /// Closes on a press outside the card.
    void mousePressEvent(QMouseEvent *event) override;
    /// Goes back from the settings or closes on Escape.
    void keyPressEvent(QKeyEvent *event) override;
    /// Keeps the card at its place when the surface is configured.
    void resizeEvent(QResizeEvent *event) override;
    /// Follows content size changes of the card.
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /// Applies the theme and rebuilds both pages, opening the given one.
    void build(bool showSettings);
    /// Sizes the card to its content and puts it at the configured place.
    void place();

    QApplication &m_app;
    Content m_content;
    QFrame *m_card;
    QWidget *m_pages = nullptr;
    Page *m_page = nullptr;
    SettingsView *m_settings = nullptr;
    /// Room taken by bars on each edge of the output.
    QMargins m_reserved{0, 32, 0, 0};
};

}  // namespace popup
