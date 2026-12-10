#include "modules/system/temperature_page.h"

#include "core/icons.h"
#include "core/widgets.h"
#include "modules/system/charts.h"
#include "modules/system/page_parts.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

namespace sys {
namespace {

/// Top of the temperature graphs, above the highest threshold the settings offer.
constexpr int kScale = 110;

}  // namespace

/// Builds the header and the cards and starts the refresh timer.
TemperaturePage::TemperaturePage(const ui::Roles &roles, QWidget *parent) : popup::Page(parent), m_roles(roles)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(ui::rem(0.6));

    auto *header = new QHBoxLayout;
    const auto headerButton = [this](const QString &glyph, const QString &name) {
        auto *button = new QToolButton(this);
        button->setIcon(ui::glyphIcon(glyph, m_roles.onSurfaceVariant, ui::rem(1.25)));
        button->setToolTip(name);
        button->setAccessibleName(name);
        button->setFocusPolicy(Qt::TabFocus);
        return button;
    };
    auto *title = new QLabel(tr("Temperatures"), this);
    title->setProperty("textRole", "section");
    auto *settings = headerButton(QStringLiteral("Settings"), tr("Settings"));
    auto *close = headerButton(QStringLiteral("Close"), tr("Close"));
    header->addWidget(title, 1);
    header->addWidget(settings);
    header->addWidget(close);
    layout->addLayout(header);
    connect(settings, &QToolButton::clicked, this, &popup::Page::settingsRequested);
    connect(close, &QToolButton::clicked, this, &popup::Page::closeRequested);

    m_cpuSensor = findCpuSensor();
    const QString gpu = findGpu();
    if (!gpu.isEmpty())
        m_gpuSensors = findGpuSensors(gpu);
    m_drives = findDrives();

    if (!m_cpuSensor.isEmpty())
        chartCard(tr("CPU"), tr("CPU temperature, last 5 minutes"), m_cpu);
    if (!m_gpuSensors.edge.isEmpty()) {
        QVBoxLayout *box = chartCard(tr("GPU"), tr("GPU temperature, last 5 minutes"), m_gpu);
        m_gpuDetail = muted(QString(), box->parentWidget());
        m_gpuDetail->setWordWrap(true);
        box->addWidget(m_gpuDetail);
    }
    if (!m_drives.isEmpty()) {
        QLabel *summary = nullptr;
        QVBoxLayout *box = card(tr("Drives"), summary, this);
        for (const DriveSensor &drive : std::as_const(m_drives)) {
            auto *line = new QHBoxLayout;
            auto *name = new ui::ElidedLabel(box->parentWidget());
            name->setFullText(drive.name);
            auto *value = new QLabel(box->parentWidget());
            line->addWidget(name, 1);
            line->addWidget(value);
            box->addLayout(line);
            m_driveValues.append(value);
        }
        layout->addWidget(box->parentWidget());
    }
    if (m_cpuSensor.isEmpty() && m_gpuSensors.edge.isEmpty() && m_drives.isEmpty())
        layout->addWidget(muted(tr("No temperature sensors found"), this));

    connect(&m_timer, &QTimer::timeout, this, &TemperaturePage::refresh);
    m_timer.start(kIntervalMs);
    refresh();
}

/// Adds a card with its caption and graph.
QVBoxLayout *TemperaturePage::chartCard(const QString &title, const QString &description, Reading &reading)
{
    QVBoxLayout *box = card(title, reading.value, this);
    box->addWidget(muted(tr("Last 5 minutes, 0–110 °C"), box->parentWidget()));
    reading.chart = new HistoryChart(m_roles, box->parentWidget());
    reading.chart->setFixedHeight(ui::rem(7));
    reading.chart->setAccessibleName(description);
    box->addWidget(reading.chart);
    layout()->addWidget(box->parentWidget());
    return box;
}

/// Words the value, draws the history and moves the threshold lines.
void TemperaturePage::show(const Reading &reading, const State &state, const QList<qint64> &times, int Sample::*field,
                           int warning, int critical)
{
    const int value = state.history.isEmpty() ? -1 : state.history.constLast().*field;
    grade(m_roles, reading.value, value < 0 ? QStringLiteral("—") : tr("%1 °C").arg(value),
          loadSeverity(value, warning, critical));
    QList<double> values;
    for (const Sample &sample : state.history)
        values.append(sample.*field);
    reading.chart->setScale(kScale);
    reading.chart->setThresholds({warning, severityColor(m_roles, Severity::Warning)},
                                 {critical, severityColor(m_roles, Severity::Critical)});
    reading.chart->setValues(times, values);
}

/// Reads the shared history and the sensors that are not part of it.
void TemperaturePage::refresh()
{
    const Preferences preferences = loadPreferences();
    const State state = sys::refresh();
    QList<qint64> times;
    for (const Sample &sample : state.history)
        times.append(sample.time);

    if (m_cpu.chart)
        show(m_cpu, state, times, &Sample::cpuTemperature, preferences.cpuTemperatureWarning,
             preferences.cpuTemperatureCritical);
    if (m_gpu.chart) {
        show(m_gpu, state, times, &Sample::gpuTemperature, preferences.gpuTemperatureWarning,
             preferences.gpuTemperatureCritical);
        QStringList parts;
        const int junction = readTemperature(m_gpuSensors.junction);
        if (junction >= 0)
            parts.append(tr("Junction %1 °C").arg(junction));
        const int memory = readTemperature(m_gpuSensors.memory);
        if (memory >= 0)
            parts.append(tr("memory %1 °C").arg(memory));
        const qint64 fan = m_gpuSensors.fan.isEmpty() ? -1 : readNumber(m_gpuSensors.fan);
        if (fan >= 0)
            parts.append(tr("fan %1 rpm").arg(fan));
        m_gpuDetail->setText(parts.join(QStringLiteral(" · ")));
    }
    for (qsizetype i = 0; i < m_drives.size(); ++i) {
        const int value = readTemperature(m_drives[i].path);
        m_driveValues[i]->setText(value < 0 ? QStringLiteral("—") : tr("%1 °C").arg(value));
    }
}

}  // namespace sys
