#pragma once

#include "audio/audio_service.h"
#include "ui/theme.h"

#include <QFrame>
#include <QMargins>
#include <QWidget>

#include <memory>

class QApplication;

namespace popup {

class SettingsView;
class SoundView;

/// A transparent layer surface over the whole output with the popup card on it: a press outside
/// the card or Escape closes it.
class PopupWindow : public QWidget {
    Q_OBJECT

public:
    /// Creates the surface on the focused output; show() maps it.
    PopupWindow(QApplication &app, audio::AudioService &audio);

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
    audio::AudioService &m_audio;
    QFrame *m_card;
    QWidget *m_pages = nullptr;
    SoundView *m_sound = nullptr;
    SettingsView *m_settings = nullptr;
    /// Room taken by bars on each edge of the output.
    QMargins m_reserved{0, 32, 0, 0};
};

}  // namespace popup
