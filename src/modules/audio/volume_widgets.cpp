#include "modules/audio/volume_widgets.h"

#include "core/icons.h"
#include "modules/audio/volume.h"

#include <QMouseEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QWheelEvent>

namespace ui {

/// Creates the button with glyphs drawn in the roles.
MuteButton::MuteButton(const Roles &roles, QWidget *parent) : QToolButton(parent), m_roles(roles)
{
    setCursor(Qt::PointingHandCursor);
    // A mouse click leaves no focus ring behind; Tab still reaches the control.
    setFocusPolicy(Qt::TabFocus);
    setIconSize({rem(1.25), rem(1.25)});
    setProperty("mute", "off");
}

/// Shows the glyph and the muted state; the name is the tooltip and accessible name.
void MuteButton::showState(const QString &glyph, bool muted, const QString &name)
{
    setIcon(glyphIcon(glyph, muted ? m_roles.onSurfaceVariant : m_roles.primary, rem(1.25)));
    setToolTip(name);
    setAccessibleName(name);
    const QString state = muted ? QStringLiteral("on") : QStringLiteral("off");
    if (property("mute").toString() == state)
        return;
    setProperty("mute", state);
    // Style sheet rules that select on a property apply only after the widget is polished again.
    style()->unpolish(this);
    style()->polish(this);
}

/// Creates the slider.
VolumeSlider::VolumeSlider(QWidget *parent) : QSlider(Qt::Horizontal, parent)
{
    setRange(0, audio::kMaxPercent);
    setSingleStep(audio::kStep);
    setPageStep(audio::kStep * 2);

    // Held keys and quick notches count as one adjustment.
    m_settle.setSingleShot(true);
    m_settle.setInterval(300);
    connect(&m_settle, &QTimer::timeout, this, &VolumeSlider::settled);
    connect(this, &QSlider::actionTriggered, this, [this] {
        if (!isSliderDown())
            m_settle.start();
    });
    connect(this, &QSlider::sliderReleased, this, [this] {
        m_settle.stop();
        emit settled();
    });
}

/// Shows a value from the sound server unless the person is dragging the handle.
void VolumeSlider::showValue(int percent)
{
    if (isSliderDown())
        return;
    const QSignalBlocker blocker(this);
    setValue(percent);
}

/// Greys the slider through a style property.
void VolumeSlider::showMuted(bool muted)
{
    if (property("muted").toBool() == muted)
        return;
    setProperty("muted", muted);
    style()->unpolish(this);
    style()->polish(this);
}

/// Jumps to the clicked point of the track; dragging continues from there.
void VolumeSlider::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        QStyleOptionSlider option;
        initStyleOption(&option);
        const QRect groove = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderGroove, this);
        const QRect handle = style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
        const int position = qRound(event->position().x()) - groove.x() - handle.width() / 2;
        // A press on the handle itself starts a drag without moving it.
        if (!handle.contains(event->position().toPoint()))
            setValue(QStyle::sliderValueFromPosition(minimum(), maximum(), position, groove.width() - handle.width()));
    }
    // The handle is now under the pointer, so the base class starts dragging it.
    QSlider::mousePressEvent(event);
}

/// Changes the value by one volume step per notch, accumulating touchpad deltas.
void VolumeSlider::wheelEvent(QWheelEvent *event)
{
    // Scrolling past a slider must not change a level, least of all unmute a microphone.
    for (QWidget *parent = parentWidget(); parent; parent = parent->parentWidget()) {
        const auto *area = qobject_cast<QScrollArea *>(parent);
        if (area && area->verticalScrollBar()->maximum() > 0) {
            event->ignore();
            return;
        }
    }
    m_wheel += event->angleDelta().y();
    const int notches = m_wheel / QWheelEvent::DefaultDeltasPerStep;
    m_wheel -= notches * QWheelEvent::DefaultDeltasPerStep;
    if (notches != 0) {
        setValue(value() + notches * audio::kStep);
        m_settle.start();
    }
    event->accept();
}

}  // namespace ui
