#include "core/application.h"

#include "core/settings.h"

#include <QCoreApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLocale>
#include <QPointer>
#include <QStandardPaths>
#include <QTranslator>

namespace core {

/// Gives the application the name of the program.
void setUpApplication(QCoreApplication &app)
{
    app.setApplicationName(QStringLiteral("waybar-menus"));
}

/// A chosen language keeps the formats of the session's territory.
void applyLanguage()
{
    static QPointer<QTranslator> translator;
    static settings::Language applied;
    const settings::Language language = settings::load().language;
    if (translator && applied == language)
        return;
    applied = language;

    QLocale locale = QLocale::system();
    if (language != settings::Language::System)
        locale = QLocale(language == settings::Language::Russian ? QLocale::Russian : QLocale::English, locale.territory());
    // Month and day names and number formats are read through the default locale.
    QLocale::setDefault(locale);

    // Deleting a translator also removes it.
    delete translator;
    translator = new QTranslator(QCoreApplication::instance());
    if (translator->load(locale, QStringLiteral("waybar-menus"), QStringLiteral("_"), QStringLiteral(":/i18n")))
        QCoreApplication::installTranslator(translator);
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
