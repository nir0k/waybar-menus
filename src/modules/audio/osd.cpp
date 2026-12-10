#include "modules/audio/osd.h"

#include "core/application.h"
#include "modules/audio/notification.h"
#include "modules/audio/osd_window.h"
#include "modules/audio/preferences.h"

#include <QApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLockFile>
#include <QProcess>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>

namespace osd {
namespace {

/// How long the hint stays after the last change, in milliseconds.
constexpr int kVisibleMs = 1500;

/// Returns a path in the runtime directory of the session.
QString runtimePath(const char *name)
{
    return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + QLatin1Char('/') + QLatin1String(name);
}

/// Sends one request to a running hint; returns false if there is none.
bool send(const QByteArray &request)
{
    QLocalSocket socket;
    socket.connectToServer(runtimePath("waybar-menus-audio-osd"));
    if (!socket.waitForConnected(100))
        return false;
    socket.write(request + '\n');
    socket.waitForBytesWritten(100);
    return true;
}

/// Returns the request that names the direction.
QByteArray requestFor(audio::Direction direction)
{
    return direction == audio::Direction::Output ? "output" : "input";
}

}  // namespace

/// Returns the lock file held while the popup is open.
QString popupLockPath()
{
    return runtimePath("waybar-menus-audio-popup.lock");
}

/// Reports the new level by a notification, or by the own hint if no service takes it.
void notify(audio::Direction direction, audio::Level level, const QString &device)
{
    if (!audio::loadPreferences().osd)
        return;
    QLockFile popup(popupLockPath());
    popup.setStaleLockTime(0);
    if (!popup.tryLock(0))
        return;
    popup.unlock();
    if (sendNotification(direction, level, device))
        return;
    if (!send(requestFor(direction))) {
        QProcess::startDetached(QCoreApplication::applicationFilePath(),
                                {QStringLiteral("audio"), QStringLiteral("osd"), QString::fromLatin1(requestFor(direction))});
    }
}

/// Hides a visible hint.
void hide()
{
    send("hide");
}

/// Runs the hint process: shows the direction and later requests until it has been idle.
int run(int argc, char **argv, audio::Direction direction)
{
    QApplication app(argc, argv);
    core::setUpApplication(app);
    core::Translation translation;

    // Only one hint exists; a process that loses the race hands its request to the winner.
    QLockFile lock(runtimePath("waybar-menus-audio-osd.lock"));
    lock.setStaleLockTime(0);
    if (!lock.tryLock(0)) {
        for (int attempt = 0; attempt < 20 && !send(requestFor(direction)); ++attempt)
            QThread::msleep(25);
        return 0;
    }
    const QString address = runtimePath("waybar-menus-audio-osd");
    QLocalServer::removeServer(address);
    QLocalServer server;
    if (!server.listen(address))
        return 1;

    audio::AudioService audio;
    audio.waitUntilReady(700);
    OsdWindow window(audio);

    QTimer idle;
    idle.setSingleShot(true);
    idle.setInterval(kVisibleMs);
    QObject::connect(&idle, &QTimer::timeout, &app, &QCoreApplication::quit);
    QObject::connect(&server, &QLocalServer::newConnection, &app, [&] {
        QLocalSocket *socket = server.nextPendingConnection();
        QObject::connect(socket, &QLocalSocket::disconnected, socket, &QObject::deleteLater);
        QObject::connect(socket, &QLocalSocket::readyRead, &app, [&, socket] {
            while (socket->canReadLine()) {
                const QByteArray request = socket->readLine().trimmed();
                if (request == "hide") {
                    app.quit();
                    return;
                }
                window.showDirection(request == "input" ? audio::Direction::Input : audio::Direction::Output);
                idle.start();
            }
        });
    });

    window.showDirection(direction);
    window.show();
    idle.start();
    return app.exec();
}

}  // namespace osd
