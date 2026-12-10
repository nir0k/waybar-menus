#include "modules/system/processes.h"

#include "modules/system/sampler.h"

#include <QDir>

#include <unistd.h>

#include <algorithm>

namespace sys {

/// Scans /proc once.
Top ProcessWatch::sample(qsizetype count)
{
    const QList<CpuTimes> cpu = parseCpuTimes(readFile(QStringLiteral("/proc/stat")));
    const quint64 total = cpu.isEmpty() ? 0 : cpu[0].total;
    const qint64 page = sysconf(_SC_PAGESIZE);

    // Processor time is measured per process, then summed by name.
    QList<Process> recent;
    QHash<int, quint64> ticks;
    for (const QString &entry : QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (!entry.at(0).isDigit())
            continue;
        Process process = parseProcess(readFile(QStringLiteral("/proc/%1/stat").arg(entry)));
        if (process.pid == 0)
            continue;
        ticks.insert(process.pid, process.ticks);
        const quint64 before = m_ticks.value(process.pid, process.ticks);
        process.ticks = process.ticks >= before ? process.ticks - before : 0;
        recent.append(process);
    }
    QList<Consumer> all;
    for (const Process &group : groupByName(recent)) {
        const double share = m_total != 0 && total > m_total ? 100.0 * group.ticks / (total - m_total) : 0;
        all.append({group.name, share, group.residentPages * page});
    }

    Top top;
    const qsizetype n = std::min(count, all.size());
    std::partial_sort(all.begin(), all.begin() + n, all.end(), [](const Consumer &a, const Consumer &b) { return a.cpu > b.cpu; });
    if (m_total != 0)
        top.cpu = all.first(n);
    std::partial_sort(all.begin(), all.begin() + n, all.end(),
                      [](const Consumer &a, const Consumer &b) { return a.memory > b.memory; });
    top.memory = all.first(n);
    m_ticks = ticks;
    m_total = total;
    return top;
}

}  // namespace sys
