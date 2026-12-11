#include "modules/bluetooth/bar.h"
#include "modules/bluetooth/rfkill.h"
#include "modules/bluetooth/state.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QTest>

#include <linux/rfkill.h>

using namespace bt;

namespace {

/// Builds the properties of a device of the first adapter.
Interfaces device(const QString &name, bool paired, bool connected, int battery = -1)
{
    Interfaces result{{kDeviceInterface, {{"Alias", name}, {"Name", name}, {"Paired", paired}, {"Connected", connected}}}};
    if (battery >= 0)
        result.insert(kBatteryInterface, {{"Percentage", battery}});
    return result;
}

/// Builds a powered adapter with the given devices.
Objects adapter(const QList<Interfaces> &devices, bool powered = true)
{
    Objects result{{"/org/bluez/hci0", {{kAdapterInterface, {{"Powered", powered}, {"Alias", "host"}}}}}};
    for (qsizetype i = 0; i < devices.size(); ++i)
        result.insert(QStringLiteral("/org/bluez/hci0/dev_%1").arg(i, 3, 10, QLatin1Char('0')), devices[i]);
    return result;
}

/// Returns the classes of a bar object as one string.
QString classes(const QJsonObject &object)
{
    QStringList result;
    for (const auto &value : object["class"].toArray())
        result.append(value.toString());
    return result.join(QLatin1Char(' '));
}

/// Writes a sysfs attribute.
void write(const QString &path, const QByteArray &value)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(value);
}

}  // namespace

/// The rules of the module, without a bus.
class BluetoothTest : public QObject {
    Q_OBJECT

private slots:
    /// The class of device decides where it is precise; the icon name covers the rest.
    void kinds()
    {
        QCOMPARE(deviceKind("audio-headset", 0x240404), Kind::Headphones);
        QCOMPARE(deviceKind("audio-card", 0x240414), Kind::Speaker);
        QCOMPARE(deviceKind("computer", 0x00010c), Kind::Laptop);
        QCOMPARE(deviceKind("computer", 0x000104), Kind::Desktop);
        QCOMPARE(deviceKind("phone", 0x5a020c), Kind::Phone);
        QCOMPARE(deviceKind("input-keyboard", 0x000540), Kind::Keyboard);
        QCOMPARE(deviceKind("input-mouse", 0x000580), Kind::Mouse);
        QCOMPARE(deviceKind("input-gaming", 0x000508), Kind::Gamepad);
        QCOMPARE(deviceKind("audio-headphones", 0), Kind::Headphones);
        QCOMPARE(deviceKind("", 0), Kind::Other);
        QCOMPARE(glyphName(Kind::Phone), "Smartphone");
        QCOMPARE(glyphName(Kind::Other), "Bluetooth");
    }

    /// Connected, paired and discovered devices are told apart; unnamed ones are not offered.
    void lists()
    {
        Objects objects = adapter({device("Zeta", true, false), device("Alpha", true, true), device("Found", false, false)});
        objects["/org/bluez/hci0/dev_900"] = {{kDeviceInterface, {{"Alias", "AA-BB"}, {"Paired", false}}}};
        objects["/org/bluez/hci1/dev_901"] = device("Elsewhere", true, true);
        const Snapshot snapshot = parseObjects(true, objects);
        QCOMPARE(connectedDevices(snapshot).size(), 1);
        QCOMPARE(pairedDevices(snapshot).first().name, "Zeta");
        QCOMPARE(discoveredDevices(snapshot).size(), 1);
        QCOMPARE(discoveredDevices(snapshot).first().name, "Found");
    }

    /// The discovered list is bounded and keeps the strongest signals.
    void bounded()
    {
        QList<Interfaces> many;
        for (int i = 0; i < 60; ++i) {
            Interfaces found = device(QStringLiteral("d%1").arg(i, 2, 10, QLatin1Char('0')), false, false);
            found[kDeviceInterface]["RSSI"] = -100 + i;
            many.append(found);
        }
        const QList<Device> shown = discoveredDevices(parseObjects(true, adapter(many)));
        QCOMPARE(shown.size(), kDiscoveredLimit);
        QCOMPARE(shown.first().name, "d40");
        QCOMPARE(shown.last().name, "d59");
    }

    /// The bar shows a charge only for exactly one connected device that reports it.
    void battery()
    {
        const RadioBlock free;
        const auto bar = [&](const QList<Interfaces> &devices) { return barBattery(parseObjects(true, adapter(devices)), free); };
        QCOMPARE(bar({device("a", true, true, 80)}), 80);
        QCOMPARE(bar({device("a", true, true, 0)}), 0);
        QCOMPARE(bar({device("a", true, true)}), -1);
        QCOMPARE(bar({device("a", true, true, 80), device("b", true, true, 70)}), -1);
        QCOMPARE(bar({device("a", true, true, 80), device("b", true, true)}), -1);
        QCOMPARE(bar({device("a", true, true), device("b", true, false, 70)}), -1);
        QCOMPARE(bar({}), -1);
    }

    /// The three states, a missing service or adapter, and the blocks.
    void states()
    {
        const Snapshot on = parseObjects(true, adapter({device("a", true, false)}));
        const Snapshot connected = parseObjects(true, adapter({device("a", true, true)}));
        const Snapshot off = parseObjects(true, adapter({}, false));
        const Snapshot none = parseObjects(false, {});
        const Snapshot bare = parseObjects(true, {});
        QCOMPARE(barState(on, {}), BarState::On);
        QCOMPARE(barState(connected, {}), BarState::Connected);
        QCOMPARE(barState(off, {}), BarState::Off);
        QCOMPARE(barState(connected, {true, false}), BarState::Off);
        QCOMPARE(barState(connected, {false, true}), BarState::Off);
        QVERIFY(unavailable(none, {}));
        QVERIFY(unavailable(bare, {}));
        QVERIFY(!unavailable(bare, {true, false}));
        QVERIFY(!unavailable(on, {}));

        QCOMPARE(powerState(none, {}).notice, PowerNotice::NoService);
        QVERIFY(!powerState(none, {}).enabled);
        QCOMPARE(powerState(bare, {}).notice, PowerNotice::NoAdapter);
        QVERIFY(!powerState(bare, {}).enabled);
        QVERIFY(powerState(bare, {true, false}).enabled);
        QCOMPARE(powerState(on, {true, true}).notice, PowerNotice::HardBlocked);
        QVERIFY(!powerState(on, {true, true}).enabled);
        QCOMPARE(powerState(off, {true, false}).notice, PowerNotice::SoftBlocked);
        QVERIFY(powerState(off, {}).enabled && !powerState(off, {}).checked);
        QVERIFY(powerState(on, {}).checked);
    }

    /// The JSON of the bar in both icon modes.
    void bar()
    {
        const Snapshot one = parseObjects(true, adapter({device("<b>Buds</b>", true, true, 80)}));
        const Snapshot two = parseObjects(true, adapter({device("a", true, true, 80), device("b", true, true, 70)}));
        const Preferences defaults;

        QJsonObject object = barStatus(one, {}, defaults, false);
        QCOMPARE(object["text"].toString(), QString::fromUcs4(U"\U000f00b1") + " 80%");
        QCOMPARE(classes(object), "connected");
        QVERIFY(object["tooltip"].toString().contains("&lt;b&gt;Buds"));
        QVERIFY(object["tooltip"].toString().contains("80%"));

        object = barStatus(one, {}, defaults, true);
        QCOMPARE(object["text"].toString(), "80%");
        QCOMPARE(classes(object), "connected design BluetoothConnected");

        object = barStatus(two, {}, defaults, false);
        QCOMPARE(object["text"].toString(), QString::fromUcs4(U"\U000f00b1"));
        QVERIFY(!object["tooltip"].toString().contains('%'));

        object = barStatus(one, {}, {true, false}, true);
        QVERIFY(!object["text"].toString().contains('%'));
        QVERIFY(!object["tooltip"].toString().contains('%'));
        QCOMPARE(classes(object), "connected design BluetoothConnected icon-only");

        QCOMPARE(barStatus(one, {}, {false, true}, false)["text"].toString(), "");
        QCOMPARE(classes(barStatus(parseObjects(false, {}), {}, defaults, false)), "off unavailable");
        QCOMPARE(classes(barStatus(one, {true, false}, defaults, false)), "off");
    }

    /// Bus errors become sentences without raw text.
    void errors()
    {
        QCOMPARE(errorText("org.bluez.Error.Failed", "br-connection-page-timeout"),
                 "The device does not answer. Check that it is on and in range.");
        QCOMPARE(errorText("org.bluez.Error.Failed", "secret raw detail"), "The operation failed.");
        QCOMPARE(errorText("org.freedesktop.DBus.Error.NoReply", ""), "The device did not answer in time.");
        QCOMPARE(passkeyText(42), "000042");
    }

    /// The switches are read from sysfs and changes written as one event for all radios.
    void rfkill()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const char *name : {"rfkill0", "rfkill1", "rfkill2"})
            QDir(dir.path()).mkpath(QStringLiteral("sys/%1").arg(name));
        const QString sys = dir.filePath("sys");
        write(sys + "/rfkill0/type", "wlan\n");
        write(sys + "/rfkill0/soft", "1\n");
        write(sys + "/rfkill1/type", "bluetooth\n");
        write(sys + "/rfkill1/soft", "0\n");
        write(sys + "/rfkill1/hard", "0\n");
        write(sys + "/rfkill2/type", "bluetooth\n");
        write(sys + "/rfkill2/soft", "0\n");
        write(sys + "/rfkill2/hard", "1\n");
        write(dir.filePath("device"), "");
        qputenv("WAYBAR_MENUS_RFKILL_SYSFS", sys.toLocal8Bit());
        qputenv("WAYBAR_MENUS_RFKILL_DEVICE", dir.filePath("device").toLocal8Bit());

        Rfkill rfkill;
        QVERIFY(!rfkill.block().soft);
        QVERIFY(rfkill.block().hard);
        QVERIFY(rfkill.setSoftBlocked(true));
        QVERIFY(rfkill.setSoftBlocked(false));
        QFile written(dir.filePath("device"));
        QVERIFY(written.open(QIODevice::ReadOnly));
        const QByteArray data = written.readAll();
        QCOMPARE(data.size(), 16);
        rfkill_event event{};
        memcpy(&event, data.constData(), 8);
        QCOMPARE(int(event.type), int(RFKILL_TYPE_BLUETOOTH));
        QCOMPARE(int(event.op), int(RFKILL_OP_CHANGE_ALL));
        QCOMPARE(int(event.soft), 1);
        QCOMPARE(int(data.at(14)), 0);

        qputenv("WAYBAR_MENUS_RFKILL_DEVICE", dir.filePath("missing/device").toLocal8Bit());
        QVERIFY(!Rfkill().setSoftBlocked(true));
    }
};

QTEST_GUILESS_MAIN(BluetoothTest)
#include "test_bluetooth.moc"
