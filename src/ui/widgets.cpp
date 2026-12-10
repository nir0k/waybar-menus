#include "ui/widgets.h"

#include "core/volume.h"
#include "ui/icons.h"

#include <QKeyEvent>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QStyleOptionComboBox>
#include <QStyleOptionSlider>
#include <QStyledItemDelegate>
#include <QStylePainter>
#include <QWheelEvent>

namespace ui {

/// Creates the group with its caption.
FieldGroup::FieldGroup(const Roles &roles, const QString &caption, QWidget *parent)
    : QWidget(parent), m_roles(roles), m_caption(caption)
{
    setAccessibleName(caption);
    // Half of the caption stands above the border, the other half needs room inside it.
    const int line = QFontMetrics(captionFont()).height();
    setContentsMargins(rem(0.7), line + rem(0.35), rem(0.7), rem(0.65));
}

/// Returns the font of the caption.
QFont FieldGroup::captionFont() const
{
    QFont result = font();
    result.setPixelSize(rem(0.85));
    return result;
}

/// Draws the outline with the gap and the caption in it; what is behind shows through.
void FieldGroup::paintEvent(QPaintEvent *)
{
    const QFontMetrics metrics(captionFont());
    const QRect caption(rem(0.625), 0, metrics.horizontalAdvance(m_caption) + rem(0.5), metrics.height());

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.save();
    painter.setClipRegion(QRegion(rect()).subtracted(caption));
    painter.setPen(QPen(m_roles.outline, 1));
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, metrics.height() / 2 + 0.5, -0.5, -0.5), 6, 6);
    painter.restore();

    painter.setFont(captionFont());
    painter.setPen(m_roles.onSurfaceVariant);
    painter.drawText(caption, Qt::AlignCenter, m_caption);
}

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
    setRange(0, core::kMaxPercent);
    setSingleStep(core::kStep);
    setPageStep(core::kStep * 2);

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
        setValue(value() + notches * core::kStep);
        m_settle.start();
    }
    event->accept();
}

/// Creates a drop-down whose width does not follow its longest item.
Dropdown::Dropdown(const Roles &roles, QWidget *parent) : QComboBox(parent), m_roles(roles)
{
    setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    setMinimumContentsLength(8);
    setFocusPolicy(Qt::StrongFocus);
    // The style sheet colours list items only with a styled delegate.
    setItemDelegate(new QStyledItemDelegate(this));
}

/// Draws the control and its chevron, eliding a long current value.
void Dropdown::paintEvent(QPaintEvent *)
{
    QStylePainter painter(this);
    QStyleOptionComboBox option;
    initStyleOption(&option);
    painter.drawComplexControl(QStyle::CC_ComboBox, option);
    const int chevron = rem(0.85);
    const QRect text = rect().adjusted(10, 0, -chevron - 16, 0);
    painter.setPen(isEnabled() ? m_roles.onSurface : m_roles.onSurfaceVariant);
    painter.drawText(text, Qt::AlignLeft | Qt::AlignVCenter,
                     fontMetrics().elidedText(currentText(), Qt::ElideRight, text.width()));
    painter.drawImage(QRect(width() - chevron - 8, (height() - chevron) / 2, chevron, chevron),
                      glyphImage(QStringLiteral("ChevronDown"), m_roles.onSurfaceVariant, chevron * 2));
}

/// Passes the wheel to the parent.
void Dropdown::wheelEvent(QWheelEvent *event)
{
    event->ignore();
}

/// Turns stepping keys into opening the list, so one stray press never changes a port or profile.
void Dropdown::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
    case Qt::Key_Home:
    case Qt::Key_End:
        showPopup();
        return;
    default:
        break;
    }
    // Typing a letter would also select an item.
    if (!event->text().isEmpty() && event->text().at(0).isLetterOrNumber()) {
        event->ignore();
        return;
    }
    QComboBox::keyPressEvent(event);
}

/// Creates an empty label.
ElidedLabel::ElidedLabel(QWidget *parent) : QLabel(parent)
{
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
}

/// Sets the full text.
void ElidedLabel::setFullText(const QString &text)
{
    m_text = text;
    setToolTip(text.toHtmlEscaped());
    setAccessibleName(text);
    elide();
}

/// Elides the text to the new width.
void ElidedLabel::resizeEvent(QResizeEvent *event)
{
    QLabel::resizeEvent(event);
    elide();
}

/// Shows as much of the full text as fits.
void ElidedLabel::elide()
{
    setTextFormat(Qt::PlainText);
    setText(fontMetrics().elidedText(m_text, Qt::ElideRight, width()));
}

}  // namespace ui
