#include "core/application.h"

#include <QCoreApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLocale>
#include <QStandardPaths>

namespace core {

/// Gives the application the name of the program.
void setUpApplication(QCoreApplication &app)
{
    app.setApplicationName(QStringLiteral("waybar-menus"));
}

/// Installs the translation, if there is one.
Translation::Translation()
{
    if (m_translator.load(QLocale::system(), QStringLiteral("waybar-menus"), QStringLiteral("_"), QStringLiteral(":/i18n")))
        QCoreApplication::installTranslator(&m_translator);
}

/// A stale socket of a crashed instance is replaced.
bool claimInstance(QLocalServer &server, const QString &name, const QByteArray &message)
{
    const QString address = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + QLatin1Char('/') + name;
    QLocalSocket running;
    running.connectToServer(address);
    if (running.waitForConnected(200)) {
        if (!message.isEmpty()) {
            running.write(message);
            running.waitForBytesWritten(200);
        }
        return false;
    }
    QLocalServer::removeServer(address);
    return server.listen(address);
}

}  // namespace core
