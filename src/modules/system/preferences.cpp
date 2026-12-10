#include "modules/system/preferences.h"

#include "core/settings.h"
#include "core/stored_enum.h"

#include <QSettings>

#include <algorithm>

namespace sys {
namespace {

// Stored names, indexed by the enumerator they describe.
const QStringList kMetrics{"free", "used"};

/// Reads a percentage; text that is not a number gives the default.
int percent(const QSettings &file, const char *key, int fallback)
{
    bool ok = false;
    const int value = file.value(QLatin1String(key), fallback).toInt(&ok);
    return ok ? std::clamp(value, 0, 100) : fallback;
}

}  // namespace

/// Reads the preferences.
Preferences loadPreferences()
{
    const QSettings file(settings::filePath(), QSettings::IniFormat);
    const Preferences d;
    return {file.value("system/disk-mount", d.diskMount).toString(),
            settings::readEnum<DiskMetric>(file, "system/disk-metric", kMetrics),
            file.value("system/show-boot", d.showBoot).toBool(),
            file.value("system/bar-cpu", d.barCpu).toBool(),
            file.value("system/bar-gpu", d.barGpu).toBool(),
            file.value("system/bar-memory", d.barMemory).toBool(),
            file.value("system/bar-disk", d.barDisk).toBool(),
            percent(file, "system/cpu-warning", d.cpuWarning),
            percent(file, "system/cpu-critical", d.cpuCritical),
            percent(file, "system/memory-warning", d.memoryWarning),
            percent(file, "system/memory-critical", d.memoryCritical),
            percent(file, "system/disk-warning", d.diskWarning),
            percent(file, "system/disk-critical", d.diskCritical),
            percent(file, "system/gpu-warning", d.gpuWarning),
            percent(file, "system/gpu-critical", d.gpuCritical)};
}

/// Writes the preferences.
void savePreferences(const Preferences &p)
{
    QSettings file(settings::filePath(), QSettings::IniFormat);
    file.setValue("system/disk-mount", p.diskMount);
    file.setValue("system/disk-metric", kMetrics[static_cast<int>(p.diskMetric)]);
    file.setValue("system/show-boot", p.showBoot);
    file.setValue("system/cpu-warning", p.cpuWarning);
    file.setValue("system/cpu-critical", p.cpuCritical);
    file.setValue("system/memory-warning", p.memoryWarning);
    file.setValue("system/memory-critical", p.memoryCritical);
    file.setValue("system/disk-warning", p.diskWarning);
    file.setValue("system/disk-critical", p.diskCritical);
    file.setValue("system/bar-cpu", p.barCpu);
    file.setValue("system/bar-gpu", p.barGpu);
    file.setValue("system/bar-memory", p.barMemory);
    file.setValue("system/bar-disk", p.barDisk);
    file.setValue("system/gpu-warning", p.gpuWarning);
    file.setValue("system/gpu-critical", p.gpuCritical);
}

}  // namespace sys
