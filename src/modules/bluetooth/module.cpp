#include "modules/bluetooth/module.h"

#include "core/application.h"
#include "core/popup_window.h"
#include "modules/bluetooth/autoswitch_service.h"
#include "modules/bluetooth/bar.h"
#include "modules/bluetooth/page.h"

#include <QApplication>
#include <QDBusConnection>
#include <QLocalServer>
#include <QSocketNotifier>

#include <csignal>
#include <unistd.h>

namespace bt {
namespace {

/// Write end of the pipe that carries a termination signal into the event loop.
int signalPipe = -1;

/// Only writes a byte, which is all a signal handler may safely do here.
void forwardSignal(int)
{
    const char byte = 1;
    [[maybe_unused]] const auto written = ::write(signalPipe, &byte, 1);
}

/// Turns the signals that end a session into a normal quit, so the adapter is restored.
void quitOnSignals(QCoreApplication &app)
{
    int ends[2];
    if (::pipe(ends) != 0)
        return;
    signalPipe = ends[1];
    auto *notifier = new QSocketNotifier(ends[0], QSocketNotifier::Read, &app);
    QObject::connect(notifier, &QSocketNotifier::activated, &app, &QCoreApplication::quit);
    for (const int number : {SIGTERM, SIGINT, SIGHUP})
        std::signal(number, forwardSignal);
}

/// Opens the popup, or closes it if it is already open.
int runPopup(int argc, char **argv)
{
    QApplication app(argc, argv);
    core::setUpApplication(app);
    core::applyLanguage();

    // Any connection asks the running popup to close.
    QLocalServer server;
    if (!core::claimInstance(server, QStringLiteral("waybar-menus-bluetooth-popup")))
        return 0;
    quitOnSignals(app);

    Client client(QDBusConnection::systemBus());
    Rfkill rfkill;
    rfkill.watch();
    client.waitUntilReady(700);

    Page *page = nullptr;
    popup::PopupWindow window(app, {QCoreApplication::translate("popup::PopupWindow", "Bluetooth"),
                                    [&](const ui::Roles &roles, QWidget *parent) -> popup::Page * {
                                        page = new Page(client, rfkill, roles, parent);
                                        return page;
                                    },
                                    QStringLiteral("bluetooth"), 28});
    QObject::connect(&server, &QLocalServer::newConnection, &window, &QWidget::close);
    window.show();
    window.setFocus();
    const int status = app.exec();
    // A click while the adapter is being restored opens a new popup instead of being swallowed.
    server.close();
    window.hide();
    page->shutdown();
    return status;
}

}  // namespace

/// Runs one Bluetooth command.
int run(int argc, char **argv, const QByteArray &command, const QByteArray &argument)
{
    Q_UNUSED(argument)
    if (command == "popup")
        return runPopup(argc, argv);

    QCoreApplication app(argc, argv);
    core::setUpApplication(app);
    core::applyLanguage();

    if (command == "export-bar-icons")
        return exportBarIcons() ? 0 : 1;
    if (command == "status") {
        // Lives with the bar module, also while the settings hide it from the bar.
        const AutoSwitchService autoSwitch;
        return followStatus();
    }
    return 2;
}

}  // namespace bt
