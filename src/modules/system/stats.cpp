#include "modules/system/stats.h"

#include <QHash>

#include <algorithm>

namespace sys {
namespace {

/// Undoes the octal escapes /proc/self/mounts uses for blanks in paths.
QString unescape(const QByteArray &field)
{
    QByteArray result;
    for (qsizetype i = 0; i < field.size(); ++i) {
        if (field[i] == '\\' && i + 3 < field.size()) {
            result += static_cast<char>(field.mid(i + 1, 3).toInt(nullptr, 8));
            i += 3;
        } else {
            result += field[i];
        }
    }
    return QString::fromUtf8(result);
}

}  // namespace

/// Filters the fixed order by the choices.
QList<QByteArray> barResources(bool cpu, bool gpu, bool memory, bool disk, bool gpuPresent)
{
    QList<QByteArray> result;
    if (cpu)
        result.append("cpu");
    if (memory)
        result.append("memory");
    if (gpu && gpuPresent)
        result.append("gpu");
    if (disk)
        result.append("disk");
    if (result.isEmpty())
        result.append("cpu");
    return result;
}

/// Reads the "cpu" lines; idle and I/O wait count as idle, guest time is already inside user time.
QList<CpuTimes> parseCpuTimes(const QByteArray &stat)
{
    QList<CpuTimes> result;
    for (const QByteArray &line : stat.split('\n')) {
        if (!line.startsWith("cpu"))
            continue;
        const QList<QByteArray> fields = line.simplified().split(' ');
        if (fields.size() < 5)
            continue;
        CpuTimes times;
        for (qsizetype i = 1; i < std::min<qsizetype>(fields.size(), 9); ++i) {
            const quint64 value = fields[i].toULongLong();
            times.total += value;
            if (i != 4 && i != 5)
                times.busy += value;
        }
        result.append(times);
    }
    return result;
}

/// Returns the busy share between two readings.
int cpuPercent(const CpuTimes &before, const CpuTimes &now)
{
    if (now.total <= before.total || now.busy < before.busy)
        return 0;
    const quint64 total = now.total - before.total;
    return static_cast<int>(std::min<quint64>(100, (100 * (now.busy - before.busy) + total / 2) / total));
}

/// Reads the values of /proc/meminfo, which are given in KiB.
Memory parseMemory(const QByteArray &meminfo)
{
    QHash<QByteArray, qint64> values;
    for (const QByteArray &line : meminfo.split('\n')) {
        const QList<QByteArray> fields = line.simplified().split(' ');
        if (fields.size() >= 2)
            values.insert(fields[0], fields[1].toLongLong() * 1024);
    }
    return {values.value("MemTotal:"), values.value("MemAvailable:"),
            values.value("Cached:") + values.value("Buffers:") + values.value("SReclaimable:"),
            values.value("SwapTotal:"), values.value("SwapFree:")};
}

/// Returns the share of memory that is not available.
int memoryPercent(const Memory &memory)
{
    if (memory.total <= 0)
        return 0;
    const qint64 used = std::clamp<qint64>(memory.total - memory.available, 0, memory.total);
    return static_cast<int>((100 * used + memory.total / 2) / memory.total);
}

/// Keeps one entry per block device, in the order of their mount points.
QList<Mount> parseMounts(const QByteArray &mounts, bool withBoot)
{
    QList<Mount> result;
    for (const QByteArray &line : mounts.split('\n')) {
        const QList<QByteArray> fields = line.split(' ');
        if (fields.size() < 3 || !fields[0].startsWith("/dev/") || fields[0].startsWith("/dev/zram")
            || fields[0].startsWith("/dev/loop"))
            continue;
        const Mount mount{unescape(fields[0]), unescape(fields[1])};
        if (!withBoot && (mount.path == QLatin1String("/boot") || mount.path == QLatin1String("/boot/efi")))
            continue;
        const auto same = std::find_if(result.begin(), result.end(), [&](const Mount &m) { return m.device == mount.device; });
        if (same == result.end())
            result.append(mount);
        else if (mount.path.size() < same->path.size())
            same->path = mount.path;
    }
    std::sort(result.begin(), result.end(), [](const Mount &a, const Mount &b) { return a.path < b.path; });
    return result;
}

/// The command name is in brackets and may itself contain brackets and blanks.
Process parseProcess(const QByteArray &stat)
{
    const qsizetype open = stat.indexOf('(');
    const qsizetype close = stat.lastIndexOf(')');
    if (open < 0 || close < open)
        return {};
    // The fields after the name start with the state, which is field 3 of proc(5).
    const QList<QByteArray> fields = stat.mid(close + 2).split(' ');
    if (fields.size() < 22)
        return {};
    return {stat.left(open).trimmed().toInt(), QString::fromUtf8(stat.mid(open + 1, close - open - 1)),
            fields[11].toULongLong() + fields[12].toULongLong(), fields[21].toLongLong()};
}

/// Sums by name, in the order the names first appear.
QList<Process> groupByName(const QList<Process> &processes)
{
    QList<Process> result;
    QList<int> counts;
    QHash<QString, qsizetype> index;
    for (const Process &process : processes) {
        const auto found = index.constFind(process.name);
        if (found == index.constEnd()) {
            index.insert(process.name, result.size());
            result.append(process);
            counts.append(1);
        } else {
            result[*found].ticks += process.ticks;
            result[*found].residentPages += process.residentPages;
            ++counts[*found];
        }
    }
    for (qsizetype i = 0; i < result.size(); ++i) {
        if (counts[i] > 1)
            result[i].name += QStringLiteral(" ×%1").arg(counts[i]);
    }
    return result;
}

/// Returns the free share of a filesystem.
int freePercent(qint64 total, qint64 free)
{
    return total <= 0 ? -1 : static_cast<int>(std::clamp<qint64>(free, 0, total) * 100 / total);
}

/// Grades a load.
Severity loadSeverity(int percent, int warning, int critical)
{
    return percent >= critical ? Severity::Critical : percent >= warning ? Severity::Warning : Severity::Normal;
}

/// Grades free space.
Severity spaceSeverity(int freePercent, int warning, int critical)
{
    if (freePercent < 0)
        return Severity::Normal;
    return freePercent <= critical ? Severity::Critical : freePercent <= warning ? Severity::Warning : Severity::Normal;
}

}  // namespace sys
