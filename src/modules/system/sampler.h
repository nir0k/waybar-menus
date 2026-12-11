#pragma once

#include "modules/system/stats.h"

#include <QList>
#include <QString>

namespace sys {

/// Time between two samples, in milliseconds.
constexpr qint64 kIntervalMs = 2000;
/// Samples kept: five minutes.
constexpr qsizetype kHistory = 150;

/// The values of one sample.
struct Sample {
    /// Time since boot, including suspend, in milliseconds.
    qint64 time = 0;
    int cpu = 0;
    int memory = 0;
    /// -1 without a supported GPU or when it cannot be read.
    int gpu = -1;
    /// Degrees Celsius; -1 without a sensor.
    int cpuTemperature = -1;
    int gpuTemperature = -1;
};

/// Sysfs files of the sensors of one graphics card; an empty path is a sensor it lacks.
struct GpuSensors {
    QString edge;
    QString junction;
    QString memory;
    /// Fan speed in revolutions per minute.
    QString fan;
};

/// A drive that reports its temperature.
struct DriveSensor {
    QString name;
    QString path;
};

/// What the processes of the module share: the counters of the last sample and the history.
struct State {
    QList<CpuTimes> cpu;
    /// Load of every processor in the last sample.
    QList<int> threads;
    QList<Sample> history;
};

/// Returns the time since boot in milliseconds, including suspend.
qint64 now();
/// Reads a small file of /proc or /sys; empty if it cannot be read.
QByteArray readFile(const QString &path);
/// Returns the sysfs directory of the GPU whose load the driver reports, or an empty string.
/// Of several the one with the most video memory is taken, which is the discrete one.
QString findGpu(const QString &drm = QStringLiteral("/sys/class/drm"));
/// Reads a number from a sysfs file; -1 if it cannot be read.
qint64 readNumber(const QString &path);
/// Returns the temperature file of the processor, or an empty string. The die temperature is
/// preferred to the control value, which some processors report with an offset.
QString findCpuSensor(const QString &hwmon = QStringLiteral("/sys/class/hwmon"));
/// Returns the sensors the driver of the card exposes under its sysfs directory.
GpuSensors findGpuSensors(const QString &device);
/// Returns the drives that report a temperature.
QList<DriveSensor> findDrives(const QString &hwmon = QStringLiteral("/sys/class/hwmon"));
/// Reads a sysfs temperature as rounded degrees Celsius; -1 if it cannot be read.
int readTemperature(const QString &path);
/// Reports whether the processor or the graphics card has a temperature sensor.
bool hasTemperatureSensors();
/// Reports whether the interval of `time` has no sample yet.
bool sampleDue(const State &state, qint64 time);
/// Adds a sample made from the counters read at `time`, dropping the oldest ones beyond the limit.
void addSample(State &state, qint64 time, const QList<CpuTimes> &cpu, int memory, int gpu = -1,
               int cpuTemperature = -1, int gpuTemperature = -1);
/// Returns the shared state, taking the sample of the current interval if no other process has.
/// The state lives in the runtime directory of the session; the first caller there waits a
/// quarter of a second to have two readings.
State refresh();

}  // namespace sys
