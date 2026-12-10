#pragma once

#include "core/popup_page.h"
#include "core/theme.h"
#include "modules/system/preferences.h"
#include "modules/system/processes.h"
#include "modules/system/sampler.h"

#include <QList>
#include <QTimer>

class QGridLayout;
class QLabel;
class QVBoxLayout;

namespace sys {

class HistoryChart;
class ThreadBars;
class UsageBar;

/// The main page of the system popup: processor and memory side by side, disks below.
class Page : public popup::Page {
    Q_OBJECT

public:
    /// Builds the page and refreshes it every interval while it exists.
    explicit Page(const ui::Roles &roles, QWidget *parent = nullptr);

private:
    /// Labels of one row of a top list.
    struct ProcessRow {
        QLabel *name;
        QLabel *value;
    };
    /// Widgets of one filesystem.
    struct DiskRow {
        QLabel *value;
        UsageBar *bar;
    };

    /// Creates a titled card and returns its layout; `summary` receives the label beside the title.
    QVBoxLayout *card(const QString &title, QLabel *&summary);
    /// Adds the rows of a top list to a card.
    QList<ProcessRow> processList(QVBoxLayout *card, const QString &title);
    /// Adds the card of the temperatures; none without a sensor.
    void temperatureCard(QVBoxLayout *layout);
    /// Brings the temperatures up to date.
    void refreshTemperatures(const State &state, const QList<qint64> &times, const Preferences &preferences);
    /// Brings every value up to date.
    void refresh();
    /// Updates the disk rows, recreating them when a filesystem appears or goes.
    void refreshDisks();
    /// Words a value with its severity and returns the colour that goes with it.
    /// `space` is set for free space, which is alarming when low rather than high.
    QColor grade(QLabel *label, const QString &text, Severity severity, bool space = false);

    ui::Roles m_roles;
    ProcessWatch m_processes;
    /// Sysfs directory of the GPU; empty without a supported one, and then there is no card.
    QString m_gpuPath;
    QLabel *m_gpu = nullptr;
    HistoryChart *m_gpuChart = nullptr;
    QLabel *m_vramDetail = nullptr;
    UsageBar *m_vramBar = nullptr;
    QString m_cpuSensor;
    GpuSensors m_gpuSensors;
    QList<DriveSensor> m_drives;
    QLabel *m_cpuTemperature = nullptr;
    HistoryChart *m_cpuTemperatureChart = nullptr;
    QLabel *m_gpuTemperature = nullptr;
    HistoryChart *m_gpuTemperatureChart = nullptr;
    QLabel *m_gpuTemperatureDetail = nullptr;
    QList<QLabel *> m_driveTemperatures;
    QTimer m_timer;
    QLabel *m_cpu = nullptr;
    QLabel *m_memory = nullptr;
    QLabel *m_diskSummary = nullptr;
    QLabel *m_memoryDetail = nullptr;
    HistoryChart *m_cpuChart = nullptr;
    HistoryChart *m_memoryChart = nullptr;
    ThreadBars *m_threads = nullptr;
    QList<ProcessRow> m_topCpu;
    QList<ProcessRow> m_topMemory;
    QVBoxLayout *m_disks = nullptr;
    QList<DiskRow> m_diskRows;
    QStringList m_mounts;
};

}  // namespace sys
