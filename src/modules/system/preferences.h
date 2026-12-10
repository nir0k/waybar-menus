#pragma once

#include "modules/system/stats.h"

#include <QString>

namespace sys {

/// Which share of the disk the bar shows.
enum class DiskMetric { Free, Used };

/// Preferences of the system module. The disk thresholds are about free space whichever share
/// the bar shows.
struct Preferences {
    QString diskMount = QStringLiteral("/");
    DiskMetric diskMetric = DiskMetric::Free;
    bool showBoot = false;
    /// What the bar shows; the popup is always complete.
    bool barCpu = true;
    bool barGpu = true;
    bool barMemory = true;
    bool barDisk = true;
    bool barTemperature = true;
    int cpuWarning = 70;
    int cpuCritical = 90;
    int memoryWarning = 75;
    int memoryCritical = 90;
    int diskWarning = 20;
    int diskCritical = 10;
    int gpuWarning = 80;
    int gpuCritical = 95;
    /// Temperature thresholds in degrees Celsius.
    int cpuTemperatureWarning = 65;
    int cpuTemperatureCritical = 75;
    int gpuTemperatureWarning = 75;
    int gpuTemperatureCritical = 90;
};

/// Reads the preferences; missing or unusable values fall back to the defaults.
Preferences loadPreferences();
/// Writes the preferences to the settings file.
void savePreferences(const Preferences &preferences);

}  // namespace sys
