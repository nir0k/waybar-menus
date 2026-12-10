#include "modules/audio/audio_service.h"

#include <PulseAudioQt/Card>
#include <PulseAudioQt/Client>
#include <PulseAudioQt/Context>
#include <PulseAudioQt/Port>
#include <PulseAudioQt/Server>
#include <PulseAudioQt/Sink>
#include <PulseAudioQt/SinkInput>
#include <PulseAudioQt/Source>
#include <PulseAudioQt/SourceOutput>

#include <QEventLoop>

#include <algorithm>

using PulseAudioQt::Context;
using PulseAudioQt::Device;
using PulseAudioQt::VolumeObject;

namespace audio {

/// Connects to the sound server; objects arrive asynchronously and are announced by changed().
AudioService::AudioService(QObject *parent) : QObject(parent)
{
    Context::setApplicationId(QStringLiteral("waybar-menus"));
    m_notify.setSingleShot(true);
    m_notify.setInterval(0);
    connect(&m_notify, &QTimer::timeout, this, [this] {
        watch();
        emit changed();
    });

    Context *context = Context::instance();
    const auto notify = [this] { m_notify.start(); };
    connect(context, &Context::sinkAdded, this, notify);
    connect(context, &Context::sinkRemoved, this, notify);
    connect(context, &Context::sourceAdded, this, notify);
    connect(context, &Context::sourceRemoved, this, notify);
    connect(context, &Context::sinkInputAdded, this, notify);
    connect(context, &Context::sinkInputRemoved, this, notify);
    connect(context, &Context::stateChanged, this, notify);
    connect(context, &Context::cardAdded, this, notify);
    connect(context, &Context::cardRemoved, this, notify);
    connect(context->server(), &PulseAudioQt::Server::defaultSinkChanged, this, notify);
    connect(context->server(), &PulseAudioQt::Server::defaultSourceChanged, this, notify);
    watch();
}

/// Subscribes to the signals of every known object; repeated calls add no duplicates.
void AudioService::watch()
{
    const auto restart = qOverload<>(&QTimer::start);
    const auto watchLevel = [this, restart](VolumeObject *object) {
        connect(object, &VolumeObject::volumeChanged, &m_notify, restart, Qt::UniqueConnection);
        connect(object, &VolumeObject::mutedChanged, &m_notify, restart, Qt::UniqueConnection);
    };
    const auto watchDevice = [this, restart, watchLevel](Device *device) {
        watchLevel(device);
        connect(device, &Device::descriptionChanged, &m_notify, restart, Qt::UniqueConnection);
        connect(device, &Device::portsChanged, &m_notify, restart, Qt::UniqueConnection);
        connect(device, &Device::activePortIndexChanged, &m_notify, restart, Qt::UniqueConnection);
    };
    Context *context = Context::instance();
    for (auto *sink : context->sinks())
        watchDevice(sink);
    for (auto *source : context->sources())
        watchDevice(source);
    for (auto *stream : context->sinkInputs())
        watchLevel(stream);
    for (auto *card : context->cards()) {
        connect(card, &PulseAudioQt::Card::activeProfileIndexChanged, &m_notify, restart, Qt::UniqueConnection);
        connect(card, &PulseAudioQt::Card::profilesChanged, &m_notify, restart, Qt::UniqueConnection);
    }
}

/// Blocks in a local event loop until the default devices are known or the timeout expires.
bool AudioService::waitUntilReady(int timeoutMs)
{
    const auto ready = [this] { return defaultDevice(Direction::Output) && defaultDevice(Direction::Input); };
    if (ready())
        return true;
    QEventLoop loop;
    connect(this, &AudioService::changed, &loop, [&] {
        if (ready())
            loop.quit();
    });
    QTimer::singleShot(timeoutMs, &loop, &QEventLoop::quit);
    loop.exec();
    // A machine without any microphone is still usable for the output.
    return defaultDevice(Direction::Output) || defaultDevice(Direction::Input);
}

/// Returns the default device of the direction, or nullptr while there is none.
Device *AudioService::defaultDevice(Direction direction) const
{
    const auto *server = Context::instance()->server();
    if (direction == Direction::Output)
        return server->defaultSink();
    Device *source = server->defaultSource();
    return source && source->name().endsWith(QLatin1String(".monitor")) ? nullptr : source;
}

/// Returns the selectable devices and ports of the direction.
QList<Choice> AudioService::choices(Direction direction) const
{
    QList<Device *> devices;
    if (direction == Direction::Output) {
        for (auto *sink : Context::instance()->sinks())
            devices.append(sink);
    } else {
        for (auto *source : Context::instance()->sources()) {
            if (!source->name().endsWith(QLatin1String(".monitor")))
                devices.append(source);
        }
    }

    const Device *current = defaultDevice(direction);
    QList<Choice> result;
    for (Device *device : std::as_const(devices)) {
        const auto ports = device->ports();
        if (ports.size() < 2) {
            result.append({device, -1, device->description(), device == current});
            continue;
        }
        for (int i = 0; i < ports.size(); ++i) {
            // The port comes first so it stays visible when the device name is cut off.
            QString label = tr("%1 – %2").arg(ports[i]->description(), device->description());
            const bool available = ports[i]->availability() != PulseAudioQt::Profile::Unavailable;
            if (!available)
                label = tr("%1 (unplugged)").arg(label);
            const bool active = device == current && static_cast<quint32>(i) == device->activePortIndex();
            result.append({device, i, label, active, available});
        }
    }
    return result;
}

/// Makes the choice the default and moves the streams that are already running to it.
void AudioService::select(Direction direction, const Choice &choice)
{
    if (!choice.device)
        return;
    if (choice.port >= 0)
        choice.device->setActivePortIndex(static_cast<quint32>(choice.port));
    choice.device->setDefault(true);

    // Streams without a client are internal (loopbacks, filters) and must stay where they are.
    Context *context = Context::instance();
    if (direction == Direction::Output) {
        for (auto *stream : context->sinkInputs()) {
            if (!stream->isVirtualStream())
                stream->setDeviceIndex(choice.device->index());
        }
        return;
    }
    const auto sources = context->sources();
    for (auto *stream : context->sourceOutputs()) {
        // A stream recording a monitor captures the output on purpose; leave it alone.
        const bool fromMicrophone = std::any_of(sources.begin(), sources.end(), [stream](const auto *source) {
            return source->index() == stream->deviceIndex() && !source->name().endsWith(QLatin1String(".monitor"));
        });
        if (!stream->isVirtualStream() && fromMicrophone)
            stream->setDeviceIndex(choice.device->index());
    }
}

/// Returns the playback streams that belong to applications.
QList<PulseAudioQt::SinkInput *> AudioService::applications() const
{
    QList<PulseAudioQt::SinkInput *> result;
    for (auto *stream : Context::instance()->sinkInputs()) {
        if (!stream->isVirtualStream() && stream->hasVolume())
            result.append(stream);
    }
    return result;
}

/// Reports whether a reset would change anything.
bool AudioService::canResetApplications() const
{
    const auto streams = applications();
    return std::any_of(streams.begin(), streams.end(), [](const auto *stream) { return level(stream) != audio::kDefaultLevel; });
}

/// Gives every application stream the default level.
void AudioService::resetApplications()
{
    for (auto *stream : applications())
        apply(stream, audio::kDefaultLevel);
}

/// Returns the level of a device or stream.
audio::Level AudioService::level(const VolumeObject *object)
{
    return {audio::toPercent(object->volume()), object->isMuted()};
}

/// Writes the parts of the level that differ from the current ones, keeping channel balance.
void AudioService::apply(VolumeObject *object, audio::Level target)
{
    const audio::Level current = level(object);
    if (target.percent != current.percent)
        object->setVolume(audio::fromPercent(target.percent));
    if (target.muted != current.muted)
        object->setMuted(target.muted);
}

}  // namespace audio
