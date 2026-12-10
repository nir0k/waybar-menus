#pragma once

#include "core/popup_page.h"
#include "core/theme.h"
#include "modules/system/preferences.h"
#include "modules/system/sampler.h"

#include <QList>
#include <QTimer>

class QLabel;
class QVBoxLayout;

namespace sys {

class HistoryChart;

/// The page of the temperature popup: processor, graphics card and drives.
class TemperaturePage : public popup::Page {
    Q_OBJECT

public:
    /// Builds a card for every sensor present and refreshes them every interval.
    explicit TemperaturePage(const ui::Roles &roles, QWidget *parent = nullptr);

private:
    /// The current value and the history of one chip.
    struct Reading {
        QLabel *value = nullptr;
        HistoryChart *chart = nullptr;
    };

    /// Adds a card with a graph; `description` names the graph for screen readers.
    QVBoxLayout *chartCard(const QString &title, const QString &description, Reading &reading);
    /// Brings every value and the threshold lines up to date.
    void refresh();
    /// Shows one chip against its thresholds.
    void show(const Reading &reading, const State &state, const QList<qint64> &times, int Sample::*field, int warning,
              int critical);

    ui::Roles m_roles;
    QString m_cpuSensor;
    GpuSensors m_gpuSensors;
    QList<DriveSensor> m_drives;
    Reading m_cpu;
    Reading m_gpu;
    QLabel *m_gpuDetail = nullptr;
    QList<QLabel *> m_driveValues;
    QTimer m_timer;
};

}  // namespace sys
