#pragma once

#include "modules/audio/audio_service.h"
#include "core/popup_page.h"
#include "core/widgets.h"
#include "modules/audio/volume_widgets.h"


class QToolButton;

namespace popup {

class AppsSection;

/// The main page of the popup: output, microphone, applications and the way to more settings.
class SoundView : public Page {
    Q_OBJECT

public:
    /// Builds the page and keeps it in step with the sound server.
    SoundView(audio::AudioService &audio, const ui::Roles &roles, QWidget *parent = nullptr);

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
