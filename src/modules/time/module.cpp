#include "modules/time/module.h"

#include "core/application.h"
#include "core/popup_window.h"
#include "modules/time/bar.h"
#include "modules/time/page.h"

#include <QApplication>
#include <QLocalServer>

namespace clk {
namespace {

/// Opens the calendar popup, or closes it if it is already open.
int runPopup(int argc, char **argv)
{
    QApplication app(argc, argv);
    core::setUpApplication(app);
    core::Translation translation;

    // Any connection asks the running popup to close.
    QLocalServer server;
    if (!core::claimInstance(server, QStringLiteral("waybar-menus-calendar-popup")))
        return 0;

    popup::PopupWindow window(app, {QCoreApplication::translate("popup::PopupWindow", "Calendar"),
                                    [](const ui::Roles &roles, QWidget *parent) -> popup::Page * {
                                        return new Page(roles, parent);
                                    },
                                    QStringLiteral("time"), 22});
    QObject::connect(&server, &QLocalServer::newConnection, &window, &QWidget::close);
    window.show();
    window.setFocus();
    return app.exec();
}

}  // namespace

/// Runs one time command.
int run(int argc, char **argv, const QByteArray &command, const QByteArray &argument)
{
    if (command == "calendar")
        return runPopup(argc, argv);
    if (command != "status" || (argument != "local" && argument != "second"))
        return 2;

    QCoreApplication app(argc, argv);
    core::setUpApplication(app);
    core::Translation translation;
    return followClock(argument);
}

}  // namespace clk
