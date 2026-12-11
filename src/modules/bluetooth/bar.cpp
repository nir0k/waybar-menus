#include "modules/bluetooth/bar.h"

#include "core/icons.h"
#include "core/settings.h"
#include "core/waybar.h"
#include "modules/bluetooth/client.h"
#include "modules/bluetooth/rfkill.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QJsonArray>
#include <QStringList>

namespace bt {
namespace {

/// Describes the state for the tooltip of the bar.
QString tooltip(const Snapshot &snapshot, const RadioBlock &block, bool withBattery)
{
    const auto text = [](const char *source) { return QCoreApplication::translate("bt::Bar", source); };
    if (unavailable(snapshot, block))
        return snapshot.service ? text(QT_TRANSLATE_NOOP("bt::Bar", "No Bluetooth adapter")) : text(QT_TRANSLATE_NOOP("bt::Bar", "The Bluetooth service is not running"));
    if (block.hard)
        return text(QT_TRANSLATE_NOOP("bt::Bar", "Bluetooth is blocked by a hardware switch"));
    if (barState(snapshot, block) == BarState::Off)
        return text(QT_TRANSLATE_NOOP("bt::Bar", "Bluetooth is off"));
    const QList<Device> connected = connectedDevices(snapshot);
    if (connected.isEmpty())
        return text(QT_TRANSLATE_NOOP("bt::Bar", "Bluetooth is on, nothing is connected"));
    QStringList lines;
    for (const Device &device : connected)
        lines.append(device.name);
    // Charges of several devices are left to the popup.
    const int battery = withBattery ? barBattery(snapshot, block) : -1;
    if (battery >= 0)
        lines.first() += QStringLiteral(" · %1%").arg(battery);
    return lines.join(QLatin1Char('\n'));
}

}  // namespace

/// Builds the waybar object.
QJsonObject barStatus(const Snapshot &snapshot, const RadioBlock &block, const Preferences &preferences, bool design)
{
    // An empty text hides the module.
    if (!preferences.bar)
        return {{"text", QString()}};
    const BarState state = barState(snapshot, block);
    const char *name = state == BarState::Connected ? "connected" : state == BarState::On ? "on" : "off";
    const QString glyph = state == BarState::Connected ? QStringLiteral("BluetoothConnected")
                          : state == BarState::On     ? QStringLiteral("Bluetooth")
                                                      : QStringLiteral("BluetoothOff");
    const int battery = preferences.barBattery ? barBattery(snapshot, block) : -1;
    const QString percent = battery < 0 ? QString() : QStringLiteral("%1%").arg(battery);

    QJsonArray classes{QLatin1String(name)};
    if (unavailable(snapshot, block))
        classes.append(QStringLiteral("unavailable"));
    QString text;
    if (design) {
        // The picture comes from the style sheet; a hair space keeps an icon-only module visible.
        classes.append(QStringLiteral("design"));
        classes.append(glyph);
        if (percent.isEmpty())
            classes.append(QStringLiteral("icon-only"));
        text = percent.isEmpty() ? QString(QChar(0x200a)) : percent;
    } else {
        const char32_t *symbol = state == BarState::Connected ? U"\U000f00b1"
                                 : state == BarState::On     ? U"\U000f00af"
                                                             : U"\U000f00b2";
        text = QString::fromUcs4(symbol);
        if (!percent.isEmpty())
            text += QLatin1Char(' ') + percent;
    }
    // Device names come from other machines and waybar reads markup.
    return {{"text", text},
            {"tooltip", tooltip(snapshot, block, preferences.barBattery).toHtmlEscaped()},
            {"class", classes}};
}

/// Writes the glyphs in the light colour of the block, and the dimmed one for a missing adapter.
bool exportBarIcons()
{
    const QStringList directory{ui::barIconDirectory()};
    const bool normal = ui::writeBarIcons({QStringLiteral("Bluetooth"), QStringLiteral("BluetoothOff"),
                                           QStringLiteral("BluetoothConnected")},
                                          QColor(0xeb, 0xdb, 0xb2), directory);
    const bool dimmed = ui::writeBarIcons({QStringLiteral("BluetoothOff")}, QColor(0xa8, 0xa8, 0x9c), directory,
                                          QStringLiteral("-unavailable"));
    return normal && dimmed;
}

/// Follows the service and the radio switches.
int followStatus()
{
    exportBarIcons();
    Client client(QDBusConnection::systemBus());
    Rfkill rfkill;
    waybar::StatusOutput output([&] {
        return barStatus(client.snapshot(), rfkill.block(), loadPreferences(),
                         settings::load().barIcons == settings::BarIcons::DesignSystem);
    });
    QObject::connect(&client, &Client::changed, &output, &waybar::StatusOutput::update);
    QObject::connect(&rfkill, &Rfkill::changed, &output, &waybar::StatusOutput::update);
    rfkill.watch();
    client.waitUntilReady(2000);
    output.start();
    return QCoreApplication::exec();
}

}  // namespace bt
