#pragma once

#include "core/theme.h"

#include <QAbstractButton>
#include <QFrame>
#include <QLabel>
#include <QMap>
#include <QScrollArea>

#include <functional>

class QPushButton;
class QToolButton;
class QVBoxLayout;

namespace bt {

struct Device;

/// A plain-text label that wraps, also inside long words.
class WrapLabel : public QLabel {
    Q_OBJECT

public:
    /// Creates an empty label.
    explicit WrapLabel(QWidget *parent = nullptr);
    /// Shows the text, which may name another machine.
    void setContent(const QString &text);
};

/// An on/off switch that applies at once.
class Switch : public QAbstractButton {
    Q_OBJECT

public:
    /// Creates a switch that is off.
    explicit Switch(const ui::Roles &roles, QWidget *parent = nullptr);
    /// Returns the size of the track with room for the focus ring.
    QSize sizeHint() const override;

protected:
    /// Draws the track, the knob on the side of its state and the focus ring.
    void paintEvent(QPaintEvent *event) override;

private:
    ui::Roles m_roles;
};

/// A scroll area as high as its content, up to a limit.
class BoundedScroll : public QScrollArea {
    Q_OBJECT

public:
    /// Creates the area around the content.
    BoundedScroll(QWidget *content, int maximum, QWidget *parent = nullptr);
    /// Returns the height of the content, cut to the limit.
    QSize sizeHint() const override;
    /// Allows the area to shrink on a low output.
    QSize minimumSizeHint() const override;

protected:
    /// Follows size changes of the content.
    bool eventFilter(QObject *watched, QEvent *event) override;
    /// Wrapped lines of the content depend on the width.
    void resizeEvent(QResizeEvent *event) override;

private:
    /// Returns the height of the content at the width of the viewport.
    int contentHeight() const;

    int m_maximum;
};

/// One device: its kind, name and state, and what can be done with it.
class DeviceRow : public QWidget {
    Q_OBJECT

public:
    /// Creates the row; `removable` adds the remove control.
    DeviceRow(const ui::Roles &roles, bool removable, QWidget *parent = nullptr);
    /// Shows the device with the state line, the error and the word of the action.
    void present(const Device &device, const QString &state, const QString &error, const QString &action, bool busy);
    /// Returns the button of the action.
    QPushButton *action() const { return m_action; }
    /// Returns the remove control, or nullptr for a row without one.
    QToolButton *removeButton() const { return m_remove; }

signals:
    /// The action was pressed.
    void activated();
    /// Removing the device was asked for.
    void removeRequested();

private:
    ui::Roles m_roles;
    QString m_glyph;
    QLabel *m_icon;
    WrapLabel *m_name;
    QLabel *m_state;
    QLabel *m_batteryIcon;
    QLabel *m_battery;
    WrapLabel *m_error;
    QPushButton *m_action;
    QToolButton *m_remove = nullptr;
};

/// A card of device rows kept by object path, so a refresh moves and updates rows instead of
/// replacing them, and the keyboard focus stays where it is.
class DeviceList : public QFrame {
    Q_OBJECT

public:
    /// Creates an empty card with a caption.
    DeviceList(const QString &title, QWidget *parent = nullptr);
    /// Shows exactly these devices in this order. `create` makes the row of a new device and
    /// `update` fills a row. The card is hidden while it is empty.
    void setDevices(const QList<Device> &devices, const std::function<DeviceRow *(const QString &path)> &create,
                    const std::function<void(DeviceRow &, const Device &)> &update);
    /// Returns the row of a device, or nullptr.
    DeviceRow *row(const QString &path) const { return m_rows.value(path); }

private:
    QVBoxLayout *m_layout;
    QMap<QString, DeviceRow *> m_rows;
};

}  // namespace bt
