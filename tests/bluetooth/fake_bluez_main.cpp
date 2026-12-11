#include "fake_bluez.h"

#include <QCoreApplication>
#include <QTextStream>

/// Runs the fake service for the demo and for the bar test:
/// `fake_bluez <rfkill directory> [none|one|two|off|noadapter|long]`. It serves on the bus of
/// DBUS_SYSTEM_BUS_ADDRESS, which must be a private one.
int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    const QStringList arguments = app.arguments();
    QTextStream err(stderr);
    // Refuses the real system bus: the address has to be given and differ from the default one.
    const QString address = qEnvironmentVariable("DBUS_SYSTEM_BUS_ADDRESS");
    if (arguments.size() < 2 || address.isEmpty() || address.contains(QLatin1String("system_bus_socket"))) {
        err << "Usage: DBUS_SYSTEM_BUS_ADDRESS=<private bus> fake_bluez <rfkill directory> [none|one|two|off|noadapter|long]\n";
        return 2;
    }
    const QString scenario = arguments.value(2, QStringLiteral("one"));

    FakeBluez fake(QDBusConnection::connectToBus(address, QStringLiteral("fake")));
    fake.createRfkill(arguments.at(1));
    if (!fake.start()) {
        err << "Cannot take org.bluez on " << address << '\n';
        return 1;
    }
    if (scenario != QLatin1String("noadapter")) {
        fake.addAdapter(true);
        const bool one = scenario == QLatin1String("one") || scenario == QLatin1String("two");
        fake.addDevice({"AA:00:00:00:00:01", "Aurora Headphones", "audio-headset", 0x240418, true, one, 78});
        fake.addDevice({"AA:00:00:00:00:02", "Desk Keyboard", "input-keyboard", 0x000540, true,
                        scenario == QLatin1String("two"), 54});
        fake.addDevice({"AA:00:00:00:00:03", "Pocket Phone", "phone", 0x5a020c, true, false, -1});
        fake.addDevice({"AA:00:00:00:00:04", "Studio Speaker", "audio-card", 0x240414, true, false, -1});
        fake.addDevice({"AA:00:00:00:00:05", "Travel Mouse", "input-mouse", 0x000580, true, false, -1});
        fake.hide({"BB:00:00:00:00:01", "Arcade Pad", "input-gaming", 0x000508, false, false, -1});
        fake.hide({"BB:00:00:00:00:02", "Workshop Laptop", "computer", 0x00010c, false, false, -1},
                  FakeBluez::Pairing::Confirm);
        fake.hide({"BB:00:00:00:00:03", "Living Room PC", "computer", 0x000104, false, false, -1},
                  FakeBluez::Pairing::Passkey);
        fake.hide({"BB:00:00:00:00:04", "Old Remote", "", 0, false, false, -1}, FakeBluez::Pairing::Pin);
        fake.hide({"BB:00:00:00:00:05", "Garden Sensor", "", 0, false, false, -1}, FakeBluez::Pairing::Hold);
        fake.hide({"BB:00:00:00:00:06", "", "", 0, false, false, -1});
        // Names that only differ at their end, to see that rows keep them whole.
        if (scenario == QLatin1String("long")) {
            fake.addDevice({"AA:00:00:00:00:06", "WH-1000XM5 Wireless Noise Cancelling Headphones", "audio-headset",
                            0x240418, true, true, 60});
            fake.addDevice({"AA:00:00:00:00:07", "[TV] Samsung Q80 Series (65)", "audio-card", 0x08043c, true, false, -1});
            for (const QString &number : {QStringLiteral("1"), QStringLiteral("2")})
                fake.addDevice({"AA:00:00:00:01:0" + number, "Paired device number " + number, "", 0, true, false, -1});
        }
        if (scenario == QLatin1String("off"))
            fake.setBlock(true, false);
    }
    return app.exec();
}
