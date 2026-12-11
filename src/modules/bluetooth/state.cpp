#include "modules/bluetooth/state.h"

#include <QCoreApplication>

#include <algorithm>

namespace bt {
namespace {

/// Reads the kind from the class of device; Other when the class does not decide it.
Kind classKind(quint32 value)
{
    const quint32 major = (value >> 8) & 0x1f;
    const quint32 minor = (value >> 2) & 0x3f;
    switch (major) {
    case 0x01:  // Computer
        if (minor == 3)
            return Kind::Laptop;
        if (minor == 1 || minor == 2)
            return Kind::Desktop;
        return minor == 4 || minor == 5 ? Kind::Phone : Kind::Other;
    case 0x02:  // Phone
        return Kind::Phone;
    case 0x04:  // Audio and video
        if (minor == 1 || minor == 2 || minor == 6)
            return Kind::Headphones;
        return minor == 5 || minor == 7 || minor == 8 || minor == 10 ? Kind::Speaker : Kind::Other;
    case 0x05: {  // Peripheral: two bits for keys and pointing, four for the rest.
        if (value & 0x40)
            return Kind::Keyboard;
        if (value & 0x80)
            return Kind::Mouse;
        const quint32 type = minor & 0x0f;
        return type == 1 || type == 2 ? Kind::Gamepad : Kind::Other;
    }
    default:
        return Kind::Other;
    }
}

/// Reads the kind from the freedesktop icon name BlueZ derives, which low energy devices have too.
Kind iconKind(const QString &icon)
{
    static const QMap<QString, Kind> kinds{
        {QStringLiteral("audio-headset"), Kind::Headphones}, {QStringLiteral("audio-headphones"), Kind::Headphones},
        {QStringLiteral("audio-speakers"), Kind::Speaker},   {QStringLiteral("audio-card"), Kind::Speaker},
        {QStringLiteral("phone"), Kind::Phone},              {QStringLiteral("computer"), Kind::Desktop},
        {QStringLiteral("input-keyboard"), Kind::Keyboard},  {QStringLiteral("input-mouse"), Kind::Mouse},
        {QStringLiteral("input-gaming"), Kind::Gamepad}};
    return kinds.value(icon, Kind::Other);
}

/// Orders devices by name as the reader reads them, then by path to stay stable.
bool byName(const Device &a, const Device &b)
{
    const int order = QString::localeAwareCompare(a.name, b.name);
    return order != 0 ? order < 0 : a.path < b.path;
}

/// Returns the matching devices ordered by name.
template <typename Predicate>
QList<Device> select(const Snapshot &snapshot, Predicate predicate)
{
    QList<Device> result;
    std::copy_if(snapshot.devices.begin(), snapshot.devices.end(), std::back_inserter(result), predicate);
    std::sort(result.begin(), result.end(), byName);
    return result;
}

}  // namespace

/// Tells the kind of a device.
Kind deviceKind(const QString &icon, quint32 classOfDevice)
{
    const Kind fromClass = classKind(classOfDevice);
    return fromClass != Kind::Other ? fromClass : iconKind(icon);
}

/// Returns the name of the glyph of a kind.
QString glyphName(Kind kind)
{
    switch (kind) {
    case Kind::Headphones: return QStringLiteral("Headphones");
    case Kind::Phone: return QStringLiteral("Smartphone");
    case Kind::Laptop: return QStringLiteral("Laptop");
    case Kind::Desktop: return QStringLiteral("Desktop");
    case Kind::Keyboard: return QStringLiteral("Keyboard");
    case Kind::Gamepad: return QStringLiteral("Gamepad");
    case Kind::Speaker: return QStringLiteral("Speaker");
    case Kind::Mouse: return QStringLiteral("Mouse");
    case Kind::Other: break;
    }
    return QStringLiteral("Bluetooth");
}

/// Builds the snapshot from the objects of the service.
Snapshot parseObjects(bool service, const Objects &objects)
{
    Snapshot result;
    result.service = service;
    if (!service)
        return result;
    for (auto object = objects.begin(); object != objects.end(); ++object) {
        const auto found = object->constFind(kAdapterInterface);
        if (found == object->constEnd())
            continue;
        const bool powered = found->value(QStringLiteral("Powered")).toBool();
        if (!result.adapter.path.isEmpty() && (result.adapter.powered || !powered))
            continue;
        result.adapter = {object.key(),
                          found->value(QStringLiteral("Alias")).toString(),
                          powered,
                          found->value(QStringLiteral("Discoverable")).toBool(),
                          found->value(QStringLiteral("Pairable")).toBool(),
                          found->value(QStringLiteral("Discovering")).toBool()};
    }
    if (result.adapter.path.isEmpty())
        return result;
    for (auto object = objects.begin(); object != objects.end(); ++object) {
        const auto found = object->constFind(kDeviceInterface);
        if (found == object->constEnd() || !object.key().startsWith(result.adapter.path + QLatin1Char('/')))
            continue;
        const QVariantMap &properties = *found;
        Device device;
        device.path = object.key();
        device.named = !properties.value(QStringLiteral("Name")).toString().isEmpty();
        device.name = properties.value(QStringLiteral("Alias")).toString();
        if (device.name.isEmpty())
            device.name = properties.value(QStringLiteral("Address")).toString();
        device.paired = properties.value(QStringLiteral("Paired")).toBool();
        device.connected = properties.value(QStringLiteral("Connected")).toBool();
        device.trusted = properties.value(QStringLiteral("Trusted")).toBool();
        device.kind = deviceKind(properties.value(QStringLiteral("Icon")).toString(),
                                 properties.value(QStringLiteral("Class")).toUInt());
        if (properties.contains(QStringLiteral("RSSI")))
            device.rssi = properties.value(QStringLiteral("RSSI")).toInt();
        const auto battery = object->constFind(kBatteryInterface);
        if (battery != object->constEnd() && battery->contains(QStringLiteral("Percentage"))) {
            const int percent = battery->value(QStringLiteral("Percentage")).toInt();
            if (percent >= 0 && percent <= 100)
                device.battery = percent;
        }
        result.devices.append(device);
    }
    return result;
}

/// Returns the connected devices.
QList<Device> connectedDevices(const Snapshot &snapshot)
{
    return select(snapshot, [](const Device &d) { return d.connected; });
}

/// Returns the paired devices that are not connected.
QList<Device> pairedDevices(const Snapshot &snapshot)
{
    return select(snapshot, [](const Device &d) { return d.paired && !d.connected; });
}

/// Returns the devices that can be added.
QList<Device> discoveredDevices(const Snapshot &snapshot, int limit)
{
    QList<Device> result = select(snapshot, [](const Device &d) { return d.named && !d.paired && !d.connected; });
    if (result.size() > limit) {
        std::stable_sort(result.begin(), result.end(), [](const Device &a, const Device &b) { return a.rssi > b.rssi; });
        result.resize(limit);
        std::sort(result.begin(), result.end(), byName);
    }
    return result;
}

/// Off without a usable, powered adapter.
BarState barState(const Snapshot &snapshot, const RadioBlock &block)
{
    if (!snapshot.service || snapshot.adapter.path.isEmpty() || !snapshot.adapter.powered || block.soft || block.hard)
        return BarState::Off;
    return connectedDevices(snapshot).isEmpty() ? BarState::On : BarState::Connected;
}

/// A blocked radio may have no adapter at all, which is off rather than missing.
bool unavailable(const Snapshot &snapshot, const RadioBlock &block)
{
    return !snapshot.service || (snapshot.adapter.path.isEmpty() && !block.soft && !block.hard);
}

/// Returns the charge of a single connected device.
int barBattery(const Snapshot &snapshot, const RadioBlock &block)
{
    if (barState(snapshot, block) != BarState::Connected)
        return -1;
    const QList<Device> connected = connectedDevices(snapshot);
    return connected.size() == 1 ? connected.first().battery : -1;
}

/// A software block can be lifted without an adapter, because some radios vanish while blocked.
Power powerState(const Snapshot &snapshot, const RadioBlock &block)
{
    const bool adapter = !snapshot.adapter.path.isEmpty();
    if (!snapshot.service)
        return {false, false, PowerNotice::NoService};
    if (block.hard)
        return {false, false, PowerNotice::HardBlocked};
    if (block.soft)
        return {false, true, PowerNotice::SoftBlocked};
    if (!adapter)
        return {false, false, PowerNotice::NoAdapter};
    return {snapshot.adapter.powered, true, PowerNotice::None};
}

/// Words a D-Bus error of the service.
QString errorText(const QString &name, const QString &message)
{
    const auto text = [](const char *source) { return QCoreApplication::translate("bt::Errors", source); };
    const QString kind = name.section(QLatin1Char('.'), -1);
    if (kind == QLatin1String("NoReply") || kind == QLatin1String("Timeout") || kind == QLatin1String("TimedOut"))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "The device did not answer in time."));
    if (kind == QLatin1String("ServiceUnknown") || kind == QLatin1String("NameHasNoOwner"))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "The Bluetooth service is not running."));
    if (kind == QLatin1String("UnknownObject") || kind == QLatin1String("DoesNotExist"))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "The device is no longer there."));
    if (kind == QLatin1String("NotReady"))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "The adapter is not ready. Try again in a moment."));
    if (kind == QLatin1String("Blocked"))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "Bluetooth is blocked."));
    if (kind == QLatin1String("InProgress"))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "Another operation is still running. Try again in a moment."));
    if (kind == QLatin1String("AuthenticationFailed"))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "Pairing failed: the codes did not match or the device refused."));
    if (kind == QLatin1String("AuthenticationRejected"))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "The device rejected the pairing."));
    if (kind == QLatin1String("AuthenticationCanceled"))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "The pairing was cancelled."));
    if (kind == QLatin1String("AuthenticationTimeout"))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "The pairing took too long."));
    if (kind == QLatin1String("ConnectionAttemptFailed") || message.contains(QLatin1String("page-timeout"))
        || message.contains(QLatin1String("Host is down")))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "The device does not answer. Check that it is on and in range."));
    if (message.contains(QLatin1String("profile-unavailable")))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "No service of the device can be used by this computer."));
    if (kind == QLatin1String("NotAuthorized") || kind == QLatin1String("NotPermitted") || kind == QLatin1String("AccessDenied"))
        return text(QT_TRANSLATE_NOOP("bt::Errors", "This is not allowed."));
    return text(QT_TRANSLATE_NOOP("bt::Errors", "The operation failed."));
}

/// Adds the advice to the reasons that have none.
QString deviceErrorText(const QString &name, const QString &message)
{
    const QString reason = errorText(name, message);
    const QString kind = name.section(QLatin1Char('.'), -1);
    const bool silent = kind == QLatin1String("NoReply") || kind == QLatin1String("Timeout")
                        || kind == QLatin1String("TimedOut") || kind == QLatin1String("Failed");
    // A failure that errorText words by its message already says enough.
    if (!silent || message.contains(QLatin1String("page-timeout")) || message.contains(QLatin1String("Host is down"))
        || message.contains(QLatin1String("profile-unavailable")))
        return reason;
    return reason + QLatin1Char(' ')
           + QCoreApplication::translate("bt::Errors", "Check that the device is on and nearby, then try again.");
}

/// Formats a passkey with its leading zeros.
QString passkeyText(quint32 passkey)
{
    return QStringLiteral("%1").arg(passkey, 6, 10, QLatin1Char('0'));
}

}  // namespace bt
