#pragma once

#include "core/theme.h"

#include <QSlider>
#include <QTimer>
#include <QToolButton>

namespace ui {

/// A square button with the glyph of a level that mutes and unmutes it.
class MuteButton : public QToolButton {
    Q_OBJECT

public:
    /// Creates the button with glyphs drawn in the roles.
    explicit MuteButton(const Roles &roles, QWidget *parent = nullptr);
    /// Shows the glyph and the muted state; the name is the tooltip and accessible name.
    void showState(const QString &glyph, bool muted, const QString &name);

private:
    Roles m_roles;
};

/// A 0–100 horizontal slider that moves by the volume step per wheel notch. In a list that can
/// be scrolled the wheel scrolls the list instead.
class VolumeSlider : public QSlider {
    Q_OBJECT

public:
    /// Creates the slider.
    explicit VolumeSlider(QWidget *parent = nullptr);
    /// Shows a value from the sound server unless the person is dragging the handle.
    void showValue(int percent);
    /// Greys the slider of a muted device or stream; it stays operable.
    void showMuted(bool muted);

signals:
    /// The person finished an adjustment: on releasing the mouse, or shortly after the last
    /// key press or wheel notch.
    void settled();

protected:
    /// Jumps to the clicked point of the track; dragging continues from there.
    void mousePressEvent(QMouseEvent *event) override;
    /// Changes the value by one volume step per notch, accumulating touchpad deltas, or passes
    /// the wheel on when a surrounding list scrolls.
    void wheelEvent(QWheelEvent *event) override;

private:
    int m_wheel = 0;
    QTimer m_settle;
};

}  // namespace ui
