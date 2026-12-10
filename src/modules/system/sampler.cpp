#include "modules/system/sampler.h"

#include <QDataStream>
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>

#include <ctime>

namespace sys {
namespace {

/// Version of the stored state; another one starts a new history.
constexpr quint32 kFormat = 2;

/// Reads the processor counters.
QList<CpuTimes> readCpu()
{
    return parseCpuTimes(readFile(QStringLiteral("/proc/stat")));
}

/// Loads the stored state; a missing or damaged file gives an empty one.
State load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QDataStream in(&file);
    quint32 format = 0;
    quint32 processors = 0;
    quint32 samples = 0;
    State state;
    in >> format >> processors;
    if (format != kFormat || processors > 4096)
        return {};
    for (quint32 i = 0; i < processors; ++i) {
        CpuTimes times;
        in >> times.busy >> times.total;
        state.cpu.append(times);
    }
    in >> state.threads >> samples;
    if (samples > kHistory)
        return {};
    for (quint32 i = 0; i < samples; ++i) {
        Sample s;
        in >> s.time >> s.cpu >> s.memory >> s.gpu;
        state.history.append(s);
    }
    return in.status() == QDataStream::Ok ? state : State{};
}

/// Writes the state in one step, so readers never see half of it.
void save(const QString &path, const State &state)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return;
    QDataStream out(&file);
    out << kFormat << static_cast<quint32>(state.cpu.size());
    for (const CpuTimes &times : state.cpu)
        out << times.busy << times.total;
    out << state.threads << static_cast<quint32>(state.history.size());
    for (const Sample &s : state.history)
        out << s.time << s.cpu << s.memory << s.gpu;
    file.commit();
}

}  // namespace

/// Returns the time since boot.
qint64 now()
{
    timespec time{};
    clock_gettime(CLOCK_BOOTTIME, &time);
    return time.tv_sec * 1000 + time.tv_nsec / 1000000;
}

/// Reads a small file.
QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

/// Looks for cards that expose their load; connectors are skipped by name.
QString findGpu(const QString &drm)
{
    QString best;
    qint64 most = -2;
    for (const QString &name : QDir(drm).entryList({QStringLiteral("card*")}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        if (name.contains(QLatin1Char('-')))
            continue;
        const QString device = drm + QLatin1Char('/') + name + QStringLiteral("/device");
        if (!QFile::exists(device + QStringLiteral("/gpu_busy_percent")))
            continue;
        const qint64 memory = readNumber(device + QStringLiteral("/mem_info_vram_total"));
        if (memory > most) {
            most = memory;
            best = device;
        }
    }
    return best;
}

/// Reads one number.
qint64 readNumber(const QString &path)
{
    bool ok = false;
    const qint64 value = readFile(path).trimmed().toLongLong(&ok);
    return ok ? value : -1;
}

/// Intervals are counted from boot, so every process agrees on them.
bool sampleDue(const State &state, qint64 time)
{
    return state.history.isEmpty() || time / kIntervalMs > state.history.constLast().time / kIntervalMs
           || time < state.history.constLast().time;
}

/// Turns counters into loads against the previous sample.
void addSample(State &state, qint64 time, const QList<CpuTimes> &cpu, int memory, int gpu)
{
    Sample sample{time, 0, memory, gpu};
    state.threads.clear();
    if (cpu.size() == state.cpu.size() && !cpu.isEmpty()) {
        sample.cpu = cpuPercent(state.cpu[0], cpu[0]);
        for (qsizetype i = 1; i < cpu.size(); ++i)
            state.threads.append(cpuPercent(state.cpu[i], cpu[i]));
    }
    state.cpu = cpu;
    state.history.append(sample);
    if (state.history.size() > kHistory)
        state.history.remove(0, state.history.size() - kHistory);
}

/// Returns the shared state.
State refresh()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)
                         + QStringLiteral("/waybar-menus-system-history");
    // Several bar modules and bars ask at the same moment; one of them does the work.
    QLockFile lock(path + QStringLiteral(".lock"));
    if (!lock.tryLock(1000))
        return load(path);
    State state = load(path);
    if (!sampleDue(state, now()))
        return state;
    if (state.cpu.isEmpty()) {
        state.cpu = readCpu();
        QThread::msleep(250);
    }
    const QString gpu = findGpu();
    addSample(state, now(), readCpu(), memoryPercent(parseMemory(readFile(QStringLiteral("/proc/meminfo")))),
              gpu.isEmpty() ? -1 : static_cast<int>(readNumber(gpu + QStringLiteral("/gpu_busy_percent"))));
    save(path, state);
    return state;
}

}  // namespace sys
