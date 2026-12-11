#include "modules/system/module.h"

#include "core/application.h"
#include "core/popup_window.h"
#include "modules/system/bar.h"
#include "modules/system/page.h"
#include "modules/system/sampler.h"
#include "modules/system/temperature_page.h"

#include <QApplication>
#include <QLocalServer>

namespace sys {
namespace {

/// Opens the utilisation or the temperature popup, or closes it if it is already open.
int runPopup(int argc, char **argv, bool temperatures)
{
    QApplication app(argc, argv);
    core::setUpApplication(app);
    core::applyLanguage();

    // Any connection asks the running popup to close.
    QLocalServer server;
    if (!core::claimInstance(server, temperatures ? QStringLiteral("waybar-menus-temperature-popup")
                                                  : QStringLiteral("waybar-menus-system-popup")))
        return 0;

    popup::Content content{QCoreApplication::translate("popup::PopupWindow", "System"),
                           [](const ui::Roles &roles, QWidget *parent) -> popup::Page * {
                               return new Page(roles, parent);
                           },
                           // A third card for the GPU needs a wider popup.
                           QStringLiteral("system"), findGpu().isEmpty() ? 46 : 66};
    if (temperatures) {
        content = {QCoreApplication::translate("sys::TemperaturePage", "Temperatures"),
                   [](const ui::Roles &roles, QWidget *parent) -> popup::Page * {
                       return new TemperaturePage(roles, parent);
                   },
                   hasTemperatureSensors() ? QStringLiteral("temperature") : QStringLiteral("system"), 30};
    }
    popup::PopupWindow window(app, content);
    QObject::connect(&server, &QLocalServer::newConnection, &window, &QWidget::close);
    window.show();
    window.setFocus();
    return app.exec();
}

}  // namespace

/// Runs one system command.
int run(int argc, char **argv, const QByteArray &command, const QByteArray &argument)
{
    if (command == "popup" || command == "temperatures")
        return runPopup(argc, argv, command == "temperatures");

    QCoreApplication app(argc, argv);
    core::setUpApplication(app);
    core::applyLanguage();

    if (command == "export-bar-icons")
        return exportBarIcons() ? 0 : 1;
    if (command == "status" && (argument == "cpu" || argument == "gpu" || argument == "memory" || argument == "disk" || argument == "temperature"))
        return followStatus(argument);
    return 2;
}

}  // namespace sys
