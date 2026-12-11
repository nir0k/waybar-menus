#include "modules/bluetooth/page.h"

#include "core/icons.h"
#include "modules/bluetooth/widgets.h"

#include <QApplication>
#include <QDBusObjectPath>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

namespace bt {
namespace {

/// Tallest the device lists get before they scroll, in rem.
constexpr double kListRem = 30;
/// Time a connection may take.
constexpr int kConnectTimeoutMs = 60000;

/// Returns the red that is readable on the surface, for errors and the destructive button.
QString errorColor(const ui::Roles &roles)
{
    return roles.dark ? QStringLiteral("#fb4934") : QStringLiteral("#9d0006");
}

/// Creates a label of plain text, which may name another machine.
WrapLabel *text(const QString &role, QWidget *parent)
{
    auto *label = new WrapLabel(parent);
    label->setProperty("textRole", role);
    return label;
}

/// Creates a view that stacks its parts.
QVBoxLayout *column(QWidget *view)
{
    auto *layout = new QVBoxLayout(view);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(ui::rem(0.6));
    return layout;
}

/// Creates a button reached by Tab, so none is highlighted before.
QPushButton *button(const QString &title, QWidget *parent)
{
    auto *result = new QPushButton(title, parent);
    result->setFocusPolicy(Qt::TabFocus);
    return result;
}

/// Returns the name of a device, or its address from the object path once it is gone.
QString nameOf(const Snapshot &snapshot, const QString &path)
{
    for (const Device &device : snapshot.devices) {
        if (device.path == path)
            return device.name;
    }
    return path.section(QStringLiteral("dev_"), -1).replace(QLatin1Char('_'), QLatin1Char(':'));
}

}  // namespace

/// Builds the header and the three views.
Page::Page(Client &client, Rfkill &rfkill, const ui::Roles &roles, QWidget *parent)
    : popup::Page(parent), m_client(client), m_rfkill(rfkill), m_roles(roles), m_power(client, rfkill), m_pairing(client)
{
    auto *layout = column(this);

    auto *header = new QHBoxLayout;
    const auto headerButton = [this](const QString &glyph, const QString &name) {
        auto *result = new QToolButton(this);
        result->setIcon(ui::glyphIcon(glyph, m_roles.onSurfaceVariant, ui::rem(1.25)));
        result->setToolTip(name);
        result->setAccessibleName(name);
        result->setFocusPolicy(Qt::TabFocus);
        watchEnter(result);
        return result;
    };
    m_back = headerButton(QStringLiteral("Back"), tr("Back"));
    m_title = new QLabel(this);
    m_title->setProperty("textRole", "section");
    m_settings = headerButton(QStringLiteral("Settings"), tr("Settings"));
    m_close = headerButton(QStringLiteral("Close"), tr("Close"));
    header->addWidget(m_back);
    header->addWidget(m_title, 1);
    header->addWidget(m_settings);
    header->addWidget(m_close);
    layout->addLayout(header);
    connect(m_back, &QToolButton::clicked, this, [this] { open(View::Main); });
    connect(m_settings, &QToolButton::clicked, this, &popup::Page::settingsRequested);
    connect(m_close, &QToolButton::clicked, this, &popup::Page::closeRequested);

    m_main = createMain();
    m_add = createAdd();
    m_confirm = createConfirm();
    layout->addWidget(m_main);
    layout->addWidget(m_add);
    layout->addWidget(m_confirm);

    connect(&m_client, &Client::changed, this, &Page::refresh);
    connect(&m_rfkill, &Rfkill::changed, this, &Page::refresh);
    connect(&m_power, &PowerControl::changed, this, &Page::refresh);
    connect(&m_pairing, &Pairing::changed, this, &Page::refresh);
    connect(&m_pairing, &Pairing::finished, this, [this](const QString &device, const QString &error) {
        if (!error.isEmpty())
            m_errors.insert(device, tr("“%1” is paired, but not connected. %2")
                                        .arg(nameOf(m_client.snapshot(), device), error));
        open(View::Main);
    });
    open(View::Main);
}

/// Creates the switch card, the notice, the lists and the button that adds a device.
QWidget *Page::createMain()
{
    auto *view = new QWidget(this);
    auto *layout = column(view);

    auto *card = new QFrame(view);
    card->setProperty("section", true);
    auto *row = new QHBoxLayout(card);
    row->setContentsMargins(ui::rem(0.8), ui::rem(0.5), ui::rem(0.6), ui::rem(0.5));
    auto *texts = new QVBoxLayout;
    texts->setSpacing(0);
    texts->addWidget(new QLabel(QStringLiteral("Bluetooth"), card));
    m_powerHint = text(QStringLiteral("muted"), card);
    texts->addWidget(m_powerHint);
    row->addLayout(texts, 1);
    m_switch = new Switch(m_roles, card);
    m_switch->setAccessibleName(QStringLiteral("Bluetooth"));
    row->addWidget(m_switch);
    watchEnter(m_switch);
    layout->addWidget(card);
    connect(m_switch, &QAbstractButton::clicked, this, [this](bool on) {
        m_power.set(on);
        refresh();
    });

    m_notice = text(QStringLiteral("muted"), view);
    layout->addWidget(m_notice);

    auto *content = new QWidget;
    auto *lists = column(content);
    m_connected = new DeviceList(tr("Connected"), content);
    m_paired = new DeviceList(tr("Paired devices"), content);
    m_empty = text(QStringLiteral("muted"), content);
    m_empty->setContent(tr("No paired devices yet."));
    lists->addWidget(m_connected);
    lists->addWidget(m_paired);
    lists->addWidget(m_empty);
    // A spare line goes below the cards instead of spreading their rows. An alignment would do
    // that too, but by the size hint, which squeezes wrapped text.
    lists->addStretch(1);
    m_lists = new BoundedScroll(content, ui::rem(kListRem), view);
    layout->addWidget(m_lists);

    m_addButton = button(tr("Add device"), view);
    watchEnter(m_addButton);
    m_addButton->setIcon(ui::glyphIcon(QStringLiteral("Add"), m_roles.onSurface, ui::rem(1)));
    layout->addWidget(m_addButton);
    connect(m_addButton, &QPushButton::clicked, this, [this] { open(View::Add); });
    return view;
}

/// Creates the note, the question card and the discovered devices.
QWidget *Page::createAdd()
{
    auto *view = new QWidget(this);
    auto *layout = column(view);
    m_visible = text(QStringLiteral("muted"), view);
    layout->addWidget(m_visible);

    m_prompt = new QFrame(view);
    m_prompt->setProperty("section", true);
    m_promptLayout = new QVBoxLayout(m_prompt);
    m_promptLayout->setContentsMargins(ui::rem(0.9), ui::rem(0.6), ui::rem(0.9), ui::rem(0.7));
    m_prompt->hide();
    layout->addWidget(m_prompt);

    m_addError = text(QStringLiteral("error"), view);
    m_addError->setStyleSheet(QStringLiteral("color: %1;").arg(errorColor(m_roles)));
    layout->addWidget(m_addError);

    auto *content = new QWidget;
    auto *list = column(content);
    m_discovered = new DeviceList(tr("Found nearby"), content);
    list->addWidget(m_discovered);
    list->addStretch(1);
    m_found = new BoundedScroll(content, ui::rem(kListRem), view);
    layout->addWidget(m_found);
    m_searching = text(QStringLiteral("muted"), view);
    layout->addWidget(m_searching);
    return view;
}

/// Creates the question, its consequence and the two buttons.
QWidget *Page::createConfirm()
{
    auto *view = new QWidget(this);
    auto *layout = column(view);
    m_question = text(QStringLiteral("section"), view);
    m_consequence = text(QStringLiteral("muted"), view);
    m_removeError = text(QStringLiteral("error"), view);
    m_removeError->setStyleSheet(QStringLiteral("color: %1;").arg(errorColor(m_roles)));
    layout->addWidget(m_question);
    layout->addWidget(m_consequence);
    layout->addWidget(m_removeError);
    auto *buttons = new QHBoxLayout;
    m_cancel = button(tr("Cancel"), view);
    m_remove = button(tr("Remove"), view);
    // The own colours would hide the focus border of the theme, so focus is drawn here.
    m_remove->setStyleSheet(QStringLiteral("QPushButton { color: %1; border-color: %1; }"
                                           "QPushButton:focus { border: 2px solid %2; padding: 5px 11px; }"
                                           "QPushButton:disabled { color: %3; border-color: %3; }")
                                .arg(errorColor(m_roles), m_roles.onSurface.name(), m_roles.onSurfaceVariant.name()));
    watchEnter(m_cancel);
    watchEnter(m_remove);
    buttons->addStretch(1);
    buttons->addWidget(m_cancel);
    buttons->addWidget(m_remove);
    layout->addLayout(buttons);
    connect(m_cancel, &QPushButton::clicked, this, [this] { open(View::Main); });
    connect(m_remove, &QPushButton::clicked, this, &Page::remove);
    return view;
}

/// Discovery and visibility last exactly as long as the add view.
void Page::open(View view)
{
    const View previous = m_view;
    m_view = view;
    if (view == View::Add && previous != View::Add)
        m_pairing.start();
    else if (view != View::Add && previous == View::Add)
        m_pairing.stop();
    m_main->setVisible(view == View::Main);
    m_add->setVisible(view == View::Add);
    m_confirm->setVisible(view == View::Confirm);
    m_back->setVisible(view != View::Main);
    m_settings->setVisible(view == View::Main);
    m_title->setText(view == View::Add ? tr("Add a device") : QStringLiteral("Bluetooth"));
    refresh();
    // The control that had the focus is hidden now.
    if (view == View::Confirm) {
        m_cancel->setFocus(Qt::TabFocusReason);
        return;
    }
    if (view == previous || !isVisible())
        return;
    // Back from the question, the reader is where they asked it.
    DeviceRow *row = nullptr;
    if (previous == View::Confirm)
        row = m_connected->row(m_removing) ? m_connected->row(m_removing) : m_paired->row(m_removing);
    if (row && row->removeButton()->isEnabled()) {
        row->removeButton()->setFocus(Qt::TabFocusReason);
        m_lists->ensureWidgetVisible(row->removeButton());
    } else {
        window()->setFocus();
    }
}

/// Reads the state once for everything shown.
void Page::refresh()
{
    const Snapshot snapshot = m_client.snapshot();
    const RadioBlock block = m_rfkill.block();
    const bool usable = barState(snapshot, block) != BarState::Off;
    // Without a working adapter there is nothing to search with or remove from.
    if (m_view == View::Add && !usable) {
        open(View::Main);
        return;
    }
    if (m_view == View::Main)
        refreshMain(snapshot, block);
    else if (m_view == View::Add)
        refreshAdd(snapshot);
    else if (!m_removePending
             && std::none_of(snapshot.devices.begin(), snapshot.devices.end(),
                             [this](const Device &d) { return d.path == m_removing; }))
        open(View::Main);
    updateGeometry();
}

/// Updates the switch, the notice and the lists.
void Page::refreshMain(const Snapshot &snapshot, const RadioBlock &block)
{
    const Power power = powerState(snapshot, block);
    const bool turningOn = m_power.isTurningOn();
    m_switch->setChecked(power.checked || turningOn);
    m_switch->setEnabled(power.enabled && !turningOn);
    const bool usable = power.checked;
    m_powerHint->setContent(turningOn       ? tr("Turning on…")
                            : power.checked ? tr("On")
                                            : tr("Off"));

    QStringList notices;
    switch (power.notice) {
    case PowerNotice::NoService: notices.append(tr("The Bluetooth service is not running.")); break;
    case PowerNotice::NoAdapter: notices.append(tr("No Bluetooth adapter was found.")); break;
    case PowerNotice::HardBlocked:
        notices.append(tr("Bluetooth is blocked by a hardware switch or key. Release it to turn Bluetooth on."));
        break;
    case PowerNotice::SoftBlocked:
        if (!turningOn)
            notices.append(tr("Bluetooth is switched off and stays off after a restart."));
        break;
    case PowerNotice::None: break;
    }
    if (!m_power.error().isEmpty())
        notices.append(m_power.error());
    m_notice->setContent(notices.join(QLatin1Char('\n')));
    m_notice->setVisible(!notices.isEmpty());

    // A row that moves between the lists takes the focus with it.
    QString focused;
    if (QWidget *widget = QApplication::focusWidget(); widget && m_lists->isAncestorOf(widget)) {
        for (QWidget *parent = widget; parent && focused.isEmpty(); parent = parent->parentWidget())
            focused = parent->property("device").toString();
    }

    const auto create = [this](const QString &path) { return createRow(path); };
    const auto update = [this](DeviceRow &row, const Device &device) {
        const QString busy = m_busy.value(device.path);
        const QString state = !busy.isEmpty() ? busy : device.connected ? tr("Connected") : tr("Not connected");
        row.present(device, state, m_errors.value(device.path), device.connected ? tr("Disconnect") : tr("Connect"),
                    !busy.isEmpty());
    };
    const QList<Device> connected = usable ? connectedDevices(snapshot) : QList<Device>();
    const QList<Device> paired = usable ? pairedDevices(snapshot) : QList<Device>();
    m_connected->setDevices(connected, create, update);
    m_paired->setDevices(paired, create, update);
    m_empty->setVisible(usable && connected.isEmpty() && paired.isEmpty());
    m_lists->setVisible(usable);
    m_addButton->setVisible(usable);

    if (!focused.isEmpty()) {
        DeviceRow *row = m_connected->row(focused) ? m_connected->row(focused) : m_paired->row(focused);
        if (row && !row->isAncestorOf(QApplication::focusWidget()))
            row->action()->setFocus(Qt::TabFocusReason);
    }
}

/// Updates what discovery has found.
void Page::refreshAdd(const Snapshot &snapshot)
{
    m_visible->setContent(snapshot.adapter.discoverable ? tr("This computer is visible as “%1”.").arg(snapshot.adapter.alias)
                                                        : tr("This computer is not visible to other devices."));
    refreshPrompt(snapshot);
    m_addError->setContent(m_pairing.error());
    m_addError->setVisible(!m_pairing.error().isEmpty());

    // One thing at a time: no new pairing while one runs or a question waits.
    const bool idle = !holdsOutsideClick();
    const QList<Device> found = discoveredDevices(snapshot);
    m_discovered->setDevices(
        found,
        [this](const QString &path) {
            auto *row = new DeviceRow(m_roles, false);
            row->setProperty("device", path);
            watchEnter(row->action());
            connect(row, &DeviceRow::activated, this, [this, path] { m_pairing.pair(path); });
            return row;
        },
        [this, idle](DeviceRow &row, const Device &device) {
            row.present(device, QString(), QString(), tr("Pair"), !idle);
        });
    m_found->setVisible(!found.isEmpty());
    m_searching->setContent(found.isEmpty() ? tr("Searching… Put the device into pairing mode.") : tr("Searching…"));
}

/// Shows the question of the agent, or the progress of the chosen device.
void Page::refreshPrompt(const Snapshot &snapshot)
{
    const Prompt prompt = m_pairing.agent().prompt();
    const Pairing::Stage stage = m_pairing.stage();
    const bool asked = prompt.type != Prompt::Type::None;
    const QString path = asked ? prompt.device : m_pairing.device();
    const QString key = asked || stage != Pairing::Stage::Idle
                            ? QStringLiteral("%1|%2|%3|%4").arg(static_cast<int>(prompt.type)).arg(static_cast<int>(stage)).arg(path, prompt.code)
                            : QString();
    if (key == m_promptKey)
        return;
    m_promptKey = key;

    const bool focus = m_prompt->isAncestorOf(QApplication::focusWidget());
    while (QLayoutItem *item = m_promptLayout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
    m_prompt->setVisible(!key.isEmpty());
    m_prompt->setFocusProxy(nullptr);
    m_prompt->setFocusPolicy(Qt::NoFocus);
    if (key.isEmpty()) {
        // Otherwise the focus would jump to the back button, one Enter from leaving the view.
        if (focus)
            window()->setFocus();
        return;
    }

    const QString name = nameOf(snapshot, path);
    // A question nobody here asked for has to say who asks.
    const bool incoming = asked && (stage == Pairing::Stage::Idle || m_pairing.device() != path);
    const QString asks = tr("“%1” wants to pair with this computer.").arg(name);
    QString message;
    QString yes;
    QString no = incoming ? tr("Reject") : tr("Cancel");
    switch (prompt.type) {
    case Prompt::Type::EnterPin:
        message = tr("Enter the PIN of “%1”. Simple devices often use 0000 or 1234.").arg(name);
        if (incoming)
            message.prepend(asks + QLatin1Char(' '));
        yes = tr("Pair");
        break;
    case Prompt::Type::EnterPasskey:
        message = tr("Enter the passkey shown by “%1”.").arg(name);
        if (incoming)
            message.prepend(asks + QLatin1Char(' '));
        yes = tr("Pair");
        break;
    case Prompt::Type::ShowPin:
    case Prompt::Type::ShowPasskey:
        message = tr("Type this code on “%1” and press Enter there.").arg(name);
        if (incoming)
            message.prepend(asks + QLatin1Char(' '));
        break;
    case Prompt::Type::Confirm:
        message = incoming ? asks + QLatin1Char(' ') + tr("Does it show this code?")
                           : tr("Does “%1” show the same code?").arg(name);
        yes = tr("Pair");
        break;
    case Prompt::Type::Authorize:
        message = asks;
        yes = tr("Pair");
        no = tr("Reject");
        break;
    case Prompt::Type::AuthorizeService:
        message = tr("Allow “%1” to use a service of this computer?").arg(name);
        yes = tr("Allow");
        no = tr("Reject");
        break;
    case Prompt::Type::None:
        message = stage == Pairing::Stage::Connecting ? tr("Connecting to “%1”…").arg(name)
                                                      : tr("Pairing with “%1”…").arg(name);
        break;
    }
    auto *label = text(QStringLiteral("body"), m_prompt);
    label->setContent(message);
    m_promptLayout->addWidget(label);

    if (!prompt.code.isEmpty()) {
        auto *code = text(QStringLiteral("body"), m_prompt);
        code->setContent(prompt.code);
        code->setAlignment(Qt::AlignCenter);
        code->setStyleSheet(QStringLiteral("font-size: %1px; font-weight: 600; letter-spacing: 3px;").arg(ui::rem(2)));
        code->setAccessibleName(tr("Code %1").arg(prompt.code));
        m_promptLayout->addWidget(code);
    }
    QLineEdit *input = nullptr;
    if (prompt.type == Prompt::Type::EnterPin || prompt.type == Prompt::Type::EnterPasskey) {
        input = new QLineEdit(m_prompt);
        const bool digits = prompt.type == Prompt::Type::EnterPasskey;
        input->setMaxLength(digits ? 6 : 16);
        input->setAccessibleName(digits ? tr("Passkey") : tr("PIN"));
        m_promptLayout->addWidget(input);
    }

    auto *buttons = new QWidget(m_prompt);
    auto *row = new QHBoxLayout(buttons);
    row->setContentsMargins(0, 0, 0, 0);
    row->addStretch(1);
    auto *refuse = button(no, buttons);
    watchEnter(refuse);
    row->addWidget(refuse);
    // Cancelling a pairing started here ends it; refusing another device only answers it.
    connect(refuse, &QPushButton::clicked, this, [this, path] {
        if (m_pairing.stage() != Pairing::Stage::Idle && m_pairing.device() == path)
            m_pairing.cancel();
        else
            m_pairing.refuse();
    });
    const auto submit = [this, input] { m_pairing.accept(input ? input->text() : QString()); };
    if (!yes.isEmpty()) {
        auto *accept = button(yes, buttons);
        watchEnter(accept);
        row->addWidget(accept);
        connect(accept, &QPushButton::clicked, this, submit);
        if (input) {
            const Prompt::Type type = prompt.type;
            accept->setEnabled(false);
            connect(input, &QLineEdit::textChanged, accept,
                    [accept, type](const QString &typed) { accept->setEnabled(Agent::acceptable(type, typed)); });
        }
    }
    m_promptLayout->addWidget(buttons);
    if (input) {
        connect(input, &QLineEdit::returnPressed, this, submit);
        // A press on the card or its disabled button leaves the typing where it was.
        m_prompt->setFocusPolicy(Qt::ClickFocus);
        m_prompt->setFocusProxy(input);
        input->setFocus(Qt::TabFocusReason);
    } else if (asked || focus) {
        // The refusal, so a stray Enter never pairs or allows anything.
        refuse->setFocus(Qt::TabFocusReason);
    }
}

/// Creates a row that connects and removes its device.
DeviceRow *Page::createRow(const QString &path)
{
    auto *row = new DeviceRow(m_roles, true);
    row->setProperty("device", path);
    watchEnter(row->action());
    watchEnter(row->removeButton());
    connect(row, &DeviceRow::activated, this, [this, path] { toggleConnection(path); });
    connect(row, &DeviceRow::removeRequested, this, [this, path] { confirmRemoval(path); });
    return row;
}

/// The row stays busy until bluetoothd answers.
void Page::toggleConnection(const QString &path)
{
    const Snapshot snapshot = m_client.snapshot();
    bool connected = false;
    for (const Device &device : snapshot.devices) {
        if (device.path == path)
            connected = device.connected;
    }
    m_errors.remove(path);
    m_busy.insert(path, connected ? tr("Disconnecting…") : tr("Connecting…"));
    m_client.call(
        path, kDeviceInterface, connected ? QStringLiteral("Disconnect") : QStringLiteral("Connect"), {}, this,
        [this, path, connected](const QString &name, const QString &message) {
            m_busy.remove(path);
            if (!name.isEmpty()) {
                const QString title = nameOf(m_client.snapshot(), path);
                m_errors.insert(path, (connected ? tr("Could not disconnect “%1”. %2") : tr("Could not connect “%1”. %2"))
                                          .arg(title, deviceErrorText(name, message)));
            }
            refresh();
        },
        kConnectTimeoutMs);
    refresh();
}

/// Names the device and says what is lost.
void Page::confirmRemoval(const QString &path)
{
    m_removing = path;
    m_removePending = false;
    const QString name = nameOf(m_client.snapshot(), path);
    m_question->setContent(tr("Remove “%1”?").arg(name));
    m_consequence->setContent(tr("It is disconnected and forgotten. To use it again, pair it anew."));
    m_removeError->hide();
    m_remove->setEnabled(true);
    m_cancel->setEnabled(true);
    open(View::Confirm);
}

/// Keeps the confirmation open until bluetoothd agreed.
void Page::remove()
{
    const QString adapter = m_client.snapshot().adapter.path;
    m_removePending = true;
    m_remove->setEnabled(false);
    m_cancel->setEnabled(false);
    m_removeError->hide();
    m_client.call(adapter, kAdapterInterface, QStringLiteral("RemoveDevice"),
                  {QVariant::fromValue(QDBusObjectPath(m_removing))}, this,
                  [this](const QString &name, const QString &message) {
                      m_removePending = false;
                      if (name.isEmpty()) {
                          m_errors.remove(m_removing);
                          if (m_view == View::Confirm)
                              open(View::Main);
                          return;
                      }
                      m_removeError->setContent(tr("Could not remove “%1”. %2")
                                                    .arg(nameOf(m_client.snapshot(), m_removing), errorText(name, message)));
                      m_removeError->show();
                      m_remove->setEnabled(true);
                      m_cancel->setEnabled(true);
                  });
}

/// The event is consumed here: passed on, it would press whatever gets the focus next.
bool Page::eventFilter(QObject *watched, QEvent *event)
{
    auto *pressed = qobject_cast<QAbstractButton *>(watched);
    if (pressed && event->type() == QEvent::KeyPress) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
            // A held key must not answer the question the first press brought up.
            if (!key->isAutoRepeat())
                pressed->click();
            return true;
        }
    }
    return popup::Page::eventFilter(watched, event);
}

/// Restores the adapter before the process ends.
void Page::shutdown()
{
    m_pairing.shutdown();
}

/// Holds the popup while a device is being added.
bool Page::holdsOutsideClick() const
{
    return m_pairing.stage() != Pairing::Stage::Idle || m_pairing.prompt().type != Prompt::Type::None;
}

/// Closes the innermost thing.
bool Page::handleEscape()
{
    if (m_view == View::Confirm) {
        if (!m_removePending)
            open(View::Main);
        return true;
    }
    if (m_view != View::Add)
        return false;
    if (holdsOutsideClick()) {
        m_pairing.cancel();
        return true;
    }
    open(View::Main);
    return true;
}

}  // namespace bt
