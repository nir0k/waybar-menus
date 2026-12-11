#pragma once

#include <QByteArray>
#include <QString>

class QCoreApplication;
class QLocalServer;

namespace core {

/// Gives the application the name of the program.
void setUpApplication(QCoreApplication &app);

/// Installs the translation and the default locale of the chosen interface language; English is
/// built in. Needs the application object. Calling it again follows a changed setting.
void applyLanguage();

/// Makes `server` the single instance of a popup or window. Returns false if one is already
/// running under that name; it has then been connected to and sent the message.
bool claimInstance(QLocalServer &server, const QString &name, const QByteArray &message = {});

}  // namespace core
