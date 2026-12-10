#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

/// Parsing and arithmetic of the system module. Everything here works on text and numbers, so it
/// is testable without the machine it describes.
namespace sys {

/// Time one processor has spent, in scheduler ticks since boot.
struct CpuTimes {
    quint64 busy = 0;
    quint64 total = 0;
};

/// Memory and swap, in bytes.
struct Memory {
    qint64 total = 0;
    qint64 available = 0;
    /// Page cache, buffers and reclaimable kernel memory.
    qint64 cache = 0;
    qint64 swapTotal = 0;
    qint64 swapFree = 0;
};

/// A mounted filesystem backed by a block device.
struct Mount {
    QString device;
    QString path;
};

/// One process as /proc/<pid>/stat describes it.
struct Process {
    int pid = 0;
    QString name;
    quint64 ticks = 0;
    qint64 residentPages = 0;
};

/// How alarming a value is.
enum class Severity { Normal, Warning, Critical };

/// Returns the resources the bar shows, in the order of the example configuration: "cpu", "gpu",
/// "memory" and "disk". A GPU needs to be present, and if nothing would be left the processor
/// load stays, because the popup opens from the bar.
QList<QByteArray> barResources(bool cpu, bool gpu, bool memory, bool disk, bool gpuPresent);
/// Reads /proc/stat: the first entry is all processors together, the rest one per processor.
QList<CpuTimes> parseCpuTimes(const QByteArray &stat);
/// Returns the busy share between two readings, rounded to a percentage from 0 to 100.
int cpuPercent(const CpuTimes &before, const CpuTimes &now);
/// Reads /proc/meminfo.
Memory parseMemory(const QByteArray &meminfo);
/// Returns the share of memory that is not available, as a rounded percentage.
int memoryPercent(const Memory &memory);
/// Reads /proc/self/mounts and keeps filesystems on block devices, one entry per device with its
/// shortest mount point; zram is not a disk. /boot and /boot/efi are left out unless asked for.
QList<Mount> parseMounts(const QByteArray &mounts, bool withBoot);
/// Reads the content of /proc/<pid>/stat; a pid of 0 means it could not be read.
Process parseProcess(const QByteArray &stat);
/// Merges processes of one name, summing their ticks and memory; the name then carries the count.
QList<Process> groupByName(const QList<Process> &processes);
/// Returns the free share of a filesystem, rounded down, or -1 if its size is unknown.
int freePercent(qint64 total, qint64 free);
/// Grades a load: reaching a threshold counts.
Severity loadSeverity(int percent, int warning, int critical);
/// Grades free space: falling to a threshold counts.
Severity spaceSeverity(int freePercent, int warning, int critical);

}  // namespace sys
