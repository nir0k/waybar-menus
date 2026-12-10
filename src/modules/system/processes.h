#pragma once

#include "modules/system/stats.h"

#include <QHash>
#include <QList>

namespace sys {

/// A process in one of the top lists.
struct Consumer {
    QString name;
    /// Share of the whole machine in percent.
    double cpu = 0;
    /// Resident memory in bytes.
    qint64 memory = 0;
};

/// The heaviest processes, by processor time and by memory.
struct Top {
    QList<Consumer> cpu;
    QList<Consumer> memory;
};

/// Reads every process on demand; nothing of this runs unless someone looks at the lists.
class ProcessWatch {
public:
    /// Returns the top processes. Processor shares are measured since the previous call and are
    /// empty on the first one.
    Top sample(qsizetype count);

private:
    QHash<int, quint64> m_ticks;
    quint64 m_total = 0;
};

}  // namespace sys
