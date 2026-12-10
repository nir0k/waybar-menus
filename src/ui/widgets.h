#pragma once

#include "ui/theme.h"

#include <QComboBox>
#include <QLabel>
#include <QSlider>
#include <QTimer>
#include <QToolButton>

namespace ui {

/// An outlined group whose small caption sits in a gap of the top border, as the label of an
/// outlined text field does. Children go into its layout.
class FieldGroup : public QWidget {
    Q_OBJECT

public:
    /// Creates the group with its caption.
    FieldGroup(const Roles &roles, const QString &caption, QWidget *parent = nullptr);

protected:
    /// Draws the outline with the gap and the caption in it; what is behind shows through.
    void paintEvent(QPaintEvent *event) override;

private:
    /// Returns the font of the caption.
    QFont captionFont() const;

    Roles m_roles;
    QString m_caption;
};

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

/// A drop-down that draws the chevron icon and ignores the wheel, so scrolling over
/// it never switches devices by accident.
class Dropdown : public QComboBox {
    Q_OBJECT

public:
    /// Creates a drop-down whose width does not follow its longest item.
    explicit Dropdown(const Roles &roles, QWidget *parent = nullptr);

protected:
    /// Draws the control and its chevron, eliding a long current value.
    void paintEvent(QPaintEvent *event) override;
    /// Passes the wheel to the parent.
    void wheelEvent(QWheelEvent *event) override;
    /// Opens the list for keys that would otherwise change the value of a closed one.
    void keyPressEvent(QKeyEvent *event) override;

private:
    Roles m_roles;
};

/// A single-line label that cuts long text with an ellipsis and keeps it in the tooltip.
class ElidedLabel : public QLabel {
    Q_OBJECT

public:
    /// Creates an empty label.
    explicit ElidedLabel(QWidget *parent = nullptr);
    /// Sets the full text.
    void setFullText(const QString &text);

protected:
    /// Elides the text to the new width.
    void resizeEvent(QResizeEvent *event) override;

private:
    /// Shows as much of the full text as fits.
    void elide();

    QString m_text;
};

}  // namespace ui
