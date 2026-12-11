#include "modules/bluetooth/rfkill.h"

#include <QDir>
#include <QFile>
#include <QSocketNotifier>

#include <fcntl.h>
#include <linux/rfkill.h>
#include <unistd.h>

namespace bt {
namespace {

/// Reads a short sysfs attribute.
QByteArray attribute(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().trimmed() : QByteArray();
}

}  // namespace

/// Takes the locations from the environment.
Rfkill::Rfkill(QObject *parent)
    : QObject(parent), m_device(qEnvironmentVariable("WAYBAR_MENUS_RFKILL_DEVICE", QStringLiteral("/dev/rfkill"))),
      m_sysfs(qEnvironmentVariable("WAYBAR_MENUS_RFKILL_SYSFS", QStringLiteral("/sys/class/rfkill")))
{
}

/// Closes the event descriptor.
Rfkill::~Rfkill()
{
    if (m_events >= 0)
        ::close(m_events);
}

/// Combines the Bluetooth entries of sysfs.
RadioBlock Rfkill::block() const
{
    RadioBlock result;
    const QDir directory(m_sysfs);
    for (const QString &entry : directory.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString path = directory.filePath(entry);
        if (attribute(path + QStringLiteral("/type")) != "bluetooth")
            continue;
        result.soft = result.soft || attribute(path + QStringLiteral("/soft")) == "1";
        result.hard = result.hard || attribute(path + QStringLiteral("/hard")) == "1";
    }
    return result;
}

/// Writes one event for all Bluetooth radios, as `rfkill block bluetooth` does.
bool Rfkill::setSoftBlocked(bool blocked)
{
    const int fd = ::open(QFile::encodeName(m_device).constData(), O_WRONLY | O_APPEND | O_CLOEXEC);
    if (fd < 0)
        return false;
    rfkill_event event{};
    event.type = RFKILL_TYPE_BLUETOOTH;
    event.op = RFKILL_OP_CHANGE_ALL;
    event.soft = blocked ? 1 : 0;
    const bool written = ::write(fd, &event, RFKILL_EVENT_SIZE_V1) == RFKILL_EVENT_SIZE_V1;
    ::close(fd);
    return written;
}

/// Reads events without blocking.
void Rfkill::watch()
{
    if (m_events >= 0)
        return;
    m_events = ::open(QFile::encodeName(m_device).constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (m_events < 0)
        return;
    auto *notifier = new QSocketNotifier(m_events, QSocketNotifier::Read, this);
    connect(notifier, &QSocketNotifier::activated, this, [this, notifier] {
        char buffer[64];
        ssize_t read = 0;
        bool any = false;
        while ((read = ::read(m_events, buffer, sizeof buffer)) > 0)
            any = true;
        // An end of file, which the kernel device never has, would wake the loop forever.
        if (read == 0)
            notifier->setEnabled(false);
        if (any)
            emit changed();
    });
}

}  // namespace bt
