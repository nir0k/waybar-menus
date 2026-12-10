#pragma once

#include "modules/audio/audio_service.h"
#include "core/theme.h"

#include <QWidget>

namespace osd {

/// The volume hint: a layer surface with a glyph, a level bar and the percentage. It takes
/// neither the keyboard nor the pointer.
class OsdWindow : public QWidget {
    Q_OBJECT

public:
    /// Creates the surface at the popup's configured place on the active output.
    explicit OsdWindow(audio::AudioService &audio);
    /// Shows the default device of the direction and follows its changes.
    void showDirection(audio::Direction direction);

protected:
    /// Draws the card with the current level.
    void paintEvent(QPaintEvent *event) override;

private:
    audio::AudioService &m_audio;
    ui::Roles m_roles;
    audio::Direction m_direction = audio::Direction::Output;
};

}  // namespace osd
