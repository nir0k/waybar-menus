#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVariantMap>

/// The rules of the Bluetooth module, free of any bus so they can be tested alone.
namespace bt {

/// Interfaces of one BlueZ object with their properties.
using Interfaces = QMap<QString, QVariantMap>;
/// All objects of the service, keyed by object path.
using Objects = QMap<QString, Interfaces>;

inline const QString kService = QStringLiteral("org.bluez");
inline const QString kAdapterInterface = QStringLiteral("org.bluez.Adapter1");
inline const QString kDeviceInterface = QStringLiteral("org.bluez.Device1");
inline const QString kBatteryInterface = QStringLiteral("org.bluez.Battery1");

/// Most discovered devices the popup lists.
inline constexpr int kDiscoveredLimit = 20;

/// What a device is, for its icon.
enum class Kind { Other, Headphones, Phone, Laptop, Desktop, Keyboard, Gamepad, Speaker, Mouse };

/// The controller; an empty path means there is none.
struct Adapter {
    QString path;
    QString alias;
    bool powered = false;
    bool discoverable = false;
    bool pairable = false;
    bool discovering = false;
};

/// One remote device of the adapter.
struct Device {
    QString path;
    /// Alias, which falls back to the address.
    QString name;
    /// Whether the device has told a name of its own.
    bool named = false;
    bool paired = false;
    bool connected = false;
    bool trusted = false;
    Kind kind = Kind::Other;
    /// Battery charge in percent; -1 when the device does not report it.
    int battery = -1;
    /// Signal strength while discovered; the lowest value when unknown.
    int rssi = -32768;
};

/// Everything the module knows about the service.
struct Snapshot {
    /// Whether bluetoothd is on the bus.
    bool service = false;
    Adapter adapter;
    QList<Device> devices;
};

/// The soft and hard block of the Bluetooth radios.
struct RadioBlock {
    bool soft = false;
    bool hard = false;
};

/// State of the bar item.
enum class BarState { Off, On, Connected };

/// Why the radio cannot be used, in the order of importance.
enum class PowerNotice { None, NoService, HardBlocked, NoAdapter, SoftBlocked };

/// What the power switch shows.
struct Power {
    bool checked = false;
    bool enabled = false;
    PowerNotice notice = PowerNotice::None;
};

/// Tells the kind of a device from its class of device and the icon name BlueZ suggests; the
/// class wins where it is more precise.
Kind deviceKind(const QString &icon, quint32 classOfDevice);
/// Returns the name of the glyph of a kind.
QString glyphName(Kind kind);
/// Builds the snapshot from the objects of the service. Takes the first powered adapter, or the
/// first one, and only the devices of that adapter.
Snapshot parseObjects(bool service, const Objects &objects);
/// Returns the connected devices, ordered by name.
QList<Device> connectedDevices(const Snapshot &snapshot);
/// Returns the paired devices that are not connected, ordered by name.
QList<Device> pairedDevices(const Snapshot &snapshot);
/// Returns up to `limit` named devices that are neither paired nor connected, the strongest
/// signals first when there are more, ordered by name.
QList<Device> discoveredDevices(const Snapshot &snapshot, int limit = kDiscoveredLimit);
/// Off without a usable, powered adapter; otherwise on or connected.
BarState barState(const Snapshot &snapshot, const RadioBlock &block);
/// Whether bluetoothd or an adapter is missing, unless a block explains the missing adapter.
bool unavailable(const Snapshot &snapshot, const RadioBlock &block);
/// Returns the charge to show in the bar: only that of a single connected device, else -1.
int barBattery(const Snapshot &snapshot, const RadioBlock &block);
/// Returns what the power switch shows.
Power powerState(const Snapshot &snapshot, const RadioBlock &block);
/// Words a D-Bus error of the service for the reader; the raw text is not shown.
QString errorText(const QString &name, const QString &message);
/// The same for an operation on a remote device, adding what to try where errorText says nothing
/// about it.
QString deviceErrorText(const QString &name, const QString &message);
/// Formats a passkey with its leading zeros.
QString passkeyText(quint32 passkey);

}  // namespace bt
