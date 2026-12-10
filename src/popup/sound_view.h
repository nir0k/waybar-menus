#pragma once

#include "audio/audio_service.h"
#include "ui/widgets.h"

#include <QWidget>

class QToolButton;

namespace popup {

class AppsSection;

/// The main page of the popup: output, microphone, applications and the way to more settings.
class SoundView : public QWidget {
    Q_OBJECT

public:
    /// Builds the page and keeps it in step with the sound server.
    SoundView(audio::AudioService &audio, const ui::Roles &roles, QWidget *parent = nullptr);

signals:
    /// The gear button was pressed.
    void settingsRequested();
    /// The popup should close.
    void closeRequested();

private:
    /// Widgets of one direction's section.
    struct Channel {
        audio::Direction direction;
        ui::MuteButton *mute;
        ui::VolumeSlider *slider;
        QLabel *percent;
        ui::Dropdown *devices;
    };

    /// Builds one direction's section and connects its controls.
    QWidget *createChannel(Channel &channel, const QString &title);
    /// Brings one section up to date with the default device and the device list.
    void refresh(Channel &channel);

    audio::AudioService &m_audio;
    ui::Roles m_roles;
    Channel m_output{audio::Direction::Output, {}, {}, {}, {}};
    Channel m_input{audio::Direction::Input, {}, {}, {}, {}};
    AppsSection *m_apps;
};

}  // namespace popup
