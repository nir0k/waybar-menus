#pragma once

#include "modules/audio/volume.h"

#include <QList>
#include <QObject>
#include <QPoint>
#include <QString>
#include <QTimer>

namespace PulseAudioQt {
class Device;
class SinkInput;
class VolumeObject;
}

namespace audio {

/// One selectable output or input: a device, or one port of a device with several ports.
struct Choice {
    PulseAudioQt::Device *device = nullptr;
    int port = -1;
    QString label;
    bool current = false;
    /// False for a port with nothing plugged in.
    bool available = true;
};

/// Direction of a device.
enum class Direction { Output, Input };

/// Access to the sound server: default devices, levels, device selection and playback streams.
/// All returned pointers belong to the library and may disappear on the next event loop turn.
class AudioService : public QObject {
    Q_OBJECT

public:
    /// Connects to the sound server; objects arrive asynchronously and are announced by changed().
    explicit AudioService(QObject *parent = nullptr);

    /// Blocks in a local event loop until the default devices are known or the timeout expires.
    bool waitUntilReady(int timeoutMs);
    /// Returns the default device of the direction, or nullptr while there is none.
    PulseAudioQt::Device *defaultDevice(Direction direction) const;
    /// Returns the selectable devices and ports of the direction.
    QList<Choice> choices(Direction direction) const;
    /// Makes the choice the default and moves the streams that are already running to it.
    void select(Direction direction, const Choice &choice);
    /// Returns the playback streams that belong to applications.
    QList<PulseAudioQt::SinkInput *> applications() const;

    /// Reports whether any application stream is muted or away from full volume.
    bool canResetApplications() const;
    /// Sets every application stream to full volume and unmutes it; devices are not touched.
    void resetApplications();

    /// Returns the level of a device or stream.
    static audio::Level level(const PulseAudioQt::VolumeObject *object);
    /// Writes the parts of the level that differ from the current ones, keeping channel balance.
    static void apply(PulseAudioQt::VolumeObject *object, audio::Level level);

signals:
    /// Emitted once per event loop turn after devices, streams, levels or defaults change.
    void changed();

private:
    /// Subscribes to the signals of every known object; repeated calls add no duplicates.
    void watch();

    QTimer m_notify;
};

}  // namespace audio
