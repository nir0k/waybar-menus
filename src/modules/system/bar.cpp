#include "modules/system/bar.h"

#include "core/format.h"
#include "core/icons.h"
#include "core/settings.h"
#include "core/waybar.h"
#include "modules/system/preferences.h"
#include "modules/system/sampler.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QStorageInfo>
#include <QTimer>

namespace sys {
namespace {

/// Returns the waybar object of a resource; a percentage below zero means it is unknown.
QJsonObject module(const char32_t *glyph, const QString &icon, int percent, Severity severity, const QString &tooltip)
{
    const bool design = settings::load().barIcons == settings::BarIcons::DesignSystem;
    const QString value = percent < 0 ? QStringLiteral("—") : QStringLiteral("%1%").arg(percent);
    QJsonArray classes{percent < 0                        ? "unavailable"
                       : severity == Severity::Critical ? "critical"
                       : severity == Severity::Warning  ? "warning"
                                                        : "normal"};
    if (design) {
        // The picture comes from the style sheet.
        classes.append(QStringLiteral("design"));
        classes.append(icon);
    }
    return {{"text", design ? value : QString::fromUcs4(glyph) + QLatin1Char(' ') + value},
            {"tooltip", tooltip.toHtmlEscaped()},
            {"class", classes}};
}

/// Builds the current object of the resource.
QJsonObject status(const QByteArray &resource)
{
    const Preferences preferences = loadPreferences();
    const QList<QByteArray> shown = barResources(preferences.barCpu, preferences.barGpu, preferences.barMemory,
                                                 preferences.barDisk, !findGpu().isEmpty());
    // An empty text hides the module; the visible ones keep the history complete.
    const qsizetype place = shown.indexOf(resource);
    if (place < 0)
        return {{"text", QString()}};
    // Marks every module but the first, so a style sheet can tell the first one from the rest.
    const auto divided = [place](QJsonObject object) {
        if (place > 0) {
            QJsonArray classes = object.value(QStringLiteral("class")).toArray();
            classes.append(QStringLiteral("joined"));
            object.insert(QStringLiteral("class"), classes);
        }
        return object;
    };
    // Every module keeps the shared history going, so the graphs are complete when the popup opens.
    const State state = refresh();
    if (resource == "cpu") {
        const int load = state.history.isEmpty() ? -1 : state.history.constLast().cpu;
        return divided(module(U"\U000f0ee0", QStringLiteral("Cpu"), load,
                              loadSeverity(load, preferences.cpuWarning, preferences.cpuCritical),
                              QCoreApplication::translate("sys::Bar", "CPU: %1%").arg(qMax(0, load))));
    }
    if (resource == "gpu") {
        const int load = state.history.isEmpty() ? -1 : state.history.constLast().gpu;
        return divided(module(U"\U000f08ae", QStringLiteral("GpuCard"), load,
                              loadSeverity(load, preferences.gpuWarning, preferences.gpuCritical),
                              QCoreApplication::translate("sys::Bar", "GPU: %1%").arg(qMax(0, load))));
    }
    if (resource == "memory") {
        const Memory memory = parseMemory(readFile(QStringLiteral("/proc/meminfo")));
        const int used = memory.total > 0 ? memoryPercent(memory) : -1;
        return divided(module(U"\U000f035b", QStringLiteral("Memory"), used,
                              loadSeverity(used, preferences.memoryWarning, preferences.memoryCritical),
                              QCoreApplication::translate("sys::Bar", "Memory: %1 of %2")
                                  .arg(core::bytes(memory.total - memory.available), core::bytes(memory.total))));
    }
    const QStorageInfo disk(preferences.diskMount);
    // A path that is not a mount point would silently describe the filesystem above it.
    const bool mounted = disk.isValid() && disk.rootPath() == preferences.diskMount;
    const int free = mounted ? freePercent(disk.bytesTotal(), disk.bytesFree()) : -1;
    const int percent = free < 0 || preferences.diskMetric == DiskMetric::Free ? free : 100 - free;
    const QString tooltip = mounted ? QCoreApplication::translate("sys::Bar", "Disk %1: %2 free of %3")
                                          .arg(preferences.diskMount, core::bytes(disk.bytesFree()),
                                               core::bytes(disk.bytesTotal()))
                                    : QCoreApplication::translate("sys::Bar", "Disk %1 is not mounted").arg(preferences.diskMount);
    return divided(module(U"\U000f02ca", QStringLiteral("HardDrive"), percent,
                          spaceSeverity(free, preferences.diskWarning, preferences.diskCritical), tooltip));
}

}  // namespace

/// Writes the glyphs in the light colour of the system block.
bool exportBarIcons()
{
    return ui::writeBarIcons({QStringLiteral("Cpu"), QStringLiteral("Memory"), QStringLiteral("HardDrive"), QStringLiteral("GpuCard")},
                             QColor(0xeb, 0xdb, 0xb2), {ui::barIconDirectory()});
}

/// Prints a line now and in every following interval, aligned so that all modules wake together.
int followStatus(const QByteArray &resource)
{
    exportBarIcons();
    waybar::StatusOutput output([resource] { return status(resource); });
    QTimer timer;
    timer.setSingleShot(true);
    timer.setTimerType(Qt::PreciseTimer);
    const auto schedule = [&timer] { timer.start(static_cast<int>(kIntervalMs - now() % kIntervalMs) + 20); };
    QObject::connect(&timer, &QTimer::timeout, &output, [&] {
        output.update();
        schedule();
    });
    output.start();
    schedule();
    return QCoreApplication::exec();
}

}  // namespace sys
