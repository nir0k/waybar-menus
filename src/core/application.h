#pragma once

#include <QByteArray>
#include <QTranslator>

class QCoreApplication;
class QLocalServer;

namespace core {

/// Gives the application the name of the program.
void setUpApplication(QCoreApplication &app);

/// The translation of the system language for as long as the object lives; English is built in.
class Translation {
public:
    /// Installs the translation, if there is one.
    Translation();

private:
    QTranslator m_translator;
};

/// Makes `server` the single instance of a popup or window. Returns false if one is already
/// running under that name; it has then been connected to and sent the message.
bool claimInstance(QLocalServer &server, const QString &name, const QByteArray &message = {});

}  // namespace core
