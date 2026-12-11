#pragma once

#include "core/popup_page.h"
#include "core/theme.h"
#include "modules/bluetooth/pairing.h"
#include "modules/bluetooth/power.h"

#include <QAbstractButton>
#include <QMap>

class QLabel;
class QLineEdit;
class QPushButton;
class QToolButton;
class QVBoxLayout;

namespace bt {

class BoundedScroll;
class DeviceList;
class DeviceRow;
class Switch;
class WrapLabel;

/// The Bluetooth popup: the power switch with the connected and paired devices, a view that adds
/// a device and a confirmation of removing one.
class Page : public popup::Page {
    Q_OBJECT

public:
    /// Builds the page over the state of the client and the radio switches.
    Page(Client &client, Rfkill &rfkill, const ui::Roles &roles, QWidget *parent = nullptr);
    /// Restores the adapter if the add view is open and waits for it; for closing the popup.
    void shutdown();

    /// A press outside must not abort a pairing or lose a question.
    bool holdsOutsideClick() const override;
    /// Leaves the confirmation, the question, the pairing or the add view.
    bool handleEscape() override;

protected:
    /// Lets Enter press a watched button, as Space does.
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    /// Which part of the page is shown.
    enum class View { Main, Add, Confirm };

    /// Creates the main view.
    QWidget *createMain();
    /// Creates the view that adds a device.
    QWidget *createAdd();
    /// Creates the confirmation of removing a device.
    QWidget *createConfirm();
    /// Switches the view, starting or stopping what belongs to it.
    void open(View view);
    /// Brings every shown control up to date.
    void refresh();
    /// Updates the switch, the notice and the device lists.
    void refreshMain(const Snapshot &snapshot, const RadioBlock &block);
    /// Updates the discovered devices and the question.
    void refreshAdd(const Snapshot &snapshot);
    /// Rebuilds the card of the question or progress when it changes, so typed text stays.
    void refreshPrompt(const Snapshot &snapshot);
    /// Makes Enter press the button, which it does only in a dialog by itself.
    void watchEnter(QAbstractButton *button) { button->installEventFilter(this); }
    /// Creates the row of a paired or connected device.
    DeviceRow *createRow(const QString &path);
    /// Connects or disconnects a paired device.
    void toggleConnection(const QString &path);
    /// Asks whether to remove the device.
    void confirmRemoval(const QString &path);
    /// Removes the device that was confirmed.
    void remove();

    Client &m_client;
    Rfkill &m_rfkill;
    ui::Roles m_roles;
    PowerControl m_power;
    Pairing m_pairing;
    View m_view = View::Main;

    QToolButton *m_back;
    QToolButton *m_close;
    QToolButton *m_settings;
    QLabel *m_title;
    QWidget *m_main;
    QWidget *m_add;
    QWidget *m_confirm;

    Switch *m_switch;
    WrapLabel *m_powerHint;
    WrapLabel *m_notice;
    BoundedScroll *m_lists;
    DeviceList *m_connected;
    DeviceList *m_paired;
    WrapLabel *m_empty;
    QPushButton *m_addButton;
    /// Operation under way per device path, as the word shown in its row.
    QMap<QString, QString> m_busy;
    /// Why the last operation of a device failed.
    QMap<QString, QString> m_errors;

    WrapLabel *m_visible;
    QWidget *m_prompt;
    QVBoxLayout *m_promptLayout;
    /// Describes the question the card shows, to tell whether it has to be rebuilt.
    QString m_promptKey;
    WrapLabel *m_addError;
    DeviceList *m_discovered;
    BoundedScroll *m_found;
    WrapLabel *m_searching;

    QString m_removing;
    bool m_removePending = false;
    WrapLabel *m_question;
    WrapLabel *m_consequence;
    WrapLabel *m_removeError;
    QPushButton *m_cancel;
    QPushButton *m_remove;
};

}  // namespace bt
