#pragma once

#include "audio/audio_service.h"
#include "ui/widgets.h"

#include <QHash>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <PulseAudioQt/SinkInput>

namespace popup {

/// The folded section with the volume of every application that is playing.
class AppsSection : public QWidget {
    Q_OBJECT

public:
    /// Creates the section, folded.
    AppsSection(audio::AudioService &audio, const ui::Roles &roles, QWidget *parent = nullptr);
    /// Brings the rows up to date with the playback streams.
    void refresh();

private:
    /// Widgets of one application's row.
    struct Row {
        QWidget *widget;
        ui::ElidedLabel *name;
        ui::MuteButton *mute;
        ui::VolumeSlider *slider;
        QLabel *percent;
    };

    /// Builds the row of a stream and connects its controls to it.
    Row createRow(PulseAudioQt::SinkInput *stream);
    /// Shows or hides the list and redraws the chevron.
    void setExpanded(bool expanded);

    audio::AudioService &m_audio;
    ui::Roles m_roles;
    QPushButton *m_header;
    QScrollArea *m_scroll;
    QVBoxLayout *m_list;
    QLabel *m_empty;
    /// Rows by stream index; an index is never reused while the server runs, unlike an address.
    QHash<quint32, Row> m_rows;
    bool m_expanded = false;
};

}  // namespace popup
