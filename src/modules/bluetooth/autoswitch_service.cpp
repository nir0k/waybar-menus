#include "modules/bluetooth/autoswitch_service.h"

#include "modules/bluetooth/preferences.h"

#include <PulseAudioQt/Card>
#include <PulseAudioQt/Context>
#include <PulseAudioQt/Server>
#include <PulseAudioQt/Sink>
#include <PulseAudioQt/SinkInput>
#include <PulseAudioQt/Source>

#include <QDeadlineTimer>
#include <QFile>
#include <QStandardPaths>

#include <pulse/pulseaudio.h>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

using PulseAudioQt::Context;

namespace bt {
namespace {

/// Returns a file of the login session. The names are those of the former script, so that its
/// handled cards are taken over and it never switches at the same time as this program.
QString sessionFile(const char *suffix)
{
    return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
           + QStringLiteral("/bluetooth-audio-autoswitch.") + QLatin1String(suffix);
}

/// Returns the names of the objects.
template<typename Object>
QStringList names(const QList<Object *> &objects)
{
    QStringList result;
    for (const Object *object : objects)
        result.append(object->name());
    return result;
}

}  // namespace

/// Starts trying to take the lock.
AutoSwitchService::AutoSwitchService(QObject *parent) : QObject(parent)
{
    m_update.setSingleShot(true);
    m_update.setInterval(0);
    connect(&m_update, &QTimer::timeout, this, &AutoSwitchService::apply);
    m_retry.setInterval(2000);
    connect(&m_retry, &QTimer::timeout, this, &AutoSwitchService::claim);
    m_retry.start();
    claim();
}

/// Releases the lock.
AutoSwitchService::~AutoSwitchService()
{
    if (m_barrier) {
        pa_operation_cancel(m_barrier);
        pa_operation_unref(m_barrier);
    }
    if (m_lock >= 0)
        ::close(m_lock);
}

/// The kernel releases the lock when its holder ends in any way.
void AutoSwitchService::claim()
{
    const int file = ::open(QFile::encodeName(sessionFile("lock")).constData(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (file < 0)
        return;
    if (::flock(file, LOCK_EX | LOCK_NB) != 0) {
        ::close(file);
        return;
    }
    m_lock = file;
    m_retry.stop();
    // Read only now: the previous holder wrote it until it ended.
    m_switch.emplace(sessionFile("cards"));

    Context::setApplicationId(QStringLiteral("waybar-menus"));
    Context *context = Context::instance();
    const auto update = [this] { m_update.start(); };
    connect(context, &Context::cardAdded, this, update);
    connect(context, &Context::cardRemoved, this, [this](PulseAudioQt::Card *card) {
        m_removed.append(card->name());
        m_update.start();
    });
    connect(context, &Context::sinkAdded, this, update);
    connect(context, &Context::sourceAdded, this, update);
    connect(context, &Context::stateChanged, this, &AutoSwitchService::serverStateChanged);
    serverStateChanged();
}

/// A lost server empties the lists, which must not be read as headsets being disconnected.
void AutoSwitchService::serverStateChanged()
{
    m_synced = false;
    m_removed.clear();
    if (m_barrier) {
        pa_operation_cancel(m_barrier);
        pa_operation_unref(m_barrier);
        m_barrier = nullptr;
    }
    // Queued: the library asks for its lists while it reports the state.
    if (Context::instance()->state() == Context::State::Ready)
        QTimer::singleShot(0, this, &AutoSwitchService::synchronize);
}

/// The server answers in order, so this answer arrives after the lists the library asked for.
void AutoSwitchService::synchronize()
{
    Context *context = Context::instance();
    if (m_barrier || m_synced || context->state() != Context::State::Ready)
        return;
    m_barrier = pa_context_get_server_info(
        context->context(),
        [](pa_context *, const pa_server_info *, void *data) {
            auto *self = static_cast<AutoSwitchService *>(data);
            pa_operation_unref(self->m_barrier);
            self->m_barrier = nullptr;
            self->m_synced = true;
            self->m_update.start();
        },
        this);
}

/// Runs once per event loop turn after cards or devices appear or disappear.
void AutoSwitchService::apply()
{
    Context *context = Context::instance();
    if (!m_synced || context->state() != Context::State::Ready)
        return;
    for (const QString &card : std::as_const(m_removed))
        m_switch->forget(card);
    m_removed.clear();

    const auto sinks = context->sinks();
    const auto sources = context->sources();
    const SwitchPlan plan = m_switch->update(names(context->cards()), names(sinks), names(sources),
                                             loadPreferences().audioSwitch,
                                             QDeadlineTimer::current().deadline());
    for (auto *sink : sinks) {
        if (!plan.sinks.contains(sink->name()))
            continue;
        context->server()->setDefaultSink(sink);
        // Playing streams may be tied to the previous output; move them once. Streams without a
        // client are internal (loopbacks, filters) and stay where they are.
        for (auto *stream : context->sinkInputs()) {
            if (!stream->isVirtualStream())
                stream->setDeviceIndex(sink->index());
        }
    }
    for (auto *source : sources) {
        if (plan.sources.contains(source->name()))
            context->server()->setDefaultSource(source);
    }
}

}  // namespace bt
