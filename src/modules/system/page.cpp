#include "modules/system/page.h"

#include "core/format.h"
#include "core/icons.h"
#include "core/widgets.h"
#include "modules/system/charts.h"

#include <QCoreApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QStorageInfo>
#include <QToolButton>
#include <QVBoxLayout>

namespace sys {
namespace {

/// Entries in each top list.
constexpr qsizetype kTopCount = 5;

/// Creates a secondary line of text.
QLabel *muted(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setProperty("textRole", "muted");
    return label;
}

}  // namespace

/// Builds the header, the three cards and starts the refresh timer.
Page::Page(const ui::Roles &roles, QWidget *parent) : popup::Page(parent), m_roles(roles)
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
    auto *title = new QLabel(tr("System"), this);
    title->setProperty("textRole", "section");
    auto *settings = headerButton(QStringLiteral("Settings"), tr("Settings"));
    auto *close = headerButton(QStringLiteral("Close"), tr("Close"));
    header->addWidget(title, 1);
    header->addWidget(settings);
    header->addWidget(close);
    layout->addLayout(header);
    connect(settings, &QToolButton::clicked, this, &popup::Page::settingsRequested);
    connect(close, &QToolButton::clicked, this, &popup::Page::closeRequested);

    auto *columns = new QHBoxLayout;
    columns->setSpacing(ui::rem(0.6));
    layout->addLayout(columns);

    QVBoxLayout *cpu = card(tr("CPU"), m_cpu);
    cpu->addWidget(muted(tr("Last 5 minutes"), cpu->parentWidget()));
    m_cpuChart = new HistoryChart(roles, this);
    m_cpuChart->setAccessibleName(tr("CPU load, last 5 minutes"));
    cpu->addWidget(m_cpuChart);
    cpu->addWidget(muted(tr("Threads"), cpu->parentWidget()));
    m_threads = new ThreadBars(roles, this);
    m_threads->setAccessibleName(tr("Load of every processor thread"));
    cpu->addWidget(m_threads);
    m_topCpu = processList(cpu, tr("Top processes · share of all threads"));
    cpu->addStretch(1);
    columns->addWidget(cpu->parentWidget(), 1);

    QVBoxLayout *memory = card(tr("Memory"), m_memory);
    memory->addWidget(muted(tr("Last 5 minutes"), memory->parentWidget()));
    m_memoryChart = new HistoryChart(roles, this);
    m_memoryChart->setAccessibleName(tr("Memory use, last 5 minutes"));
    memory->addWidget(m_memoryChart);
    m_memoryDetail = muted(QString(), this);
    // Two rows of figures take the room the thread bars take beside them.
    m_memoryDetail->setMinimumHeight(ui::rem(3.9));
    m_memoryDetail->setAlignment(Qt::AlignTop);
    memory->addWidget(m_memoryDetail);
    m_topMemory = processList(memory, tr("Top processes"));
    memory->addStretch(1);
    columns->addWidget(memory->parentWidget(), 1);

    m_gpuPath = findGpu();
    if (!m_gpuPath.isEmpty()) {
        QVBoxLayout *gpu = card(tr("GPU"), m_gpu);
        gpu->addWidget(muted(tr("Last 5 minutes"), gpu->parentWidget()));
        m_gpuChart = new HistoryChart(roles, this);
        m_gpuChart->setAccessibleName(tr("GPU load, last 5 minutes"));
        gpu->addWidget(m_gpuChart);
        m_vramDetail = muted(QString(), this);
        m_vramDetail->setWordWrap(true);
        gpu->addWidget(m_vramDetail);
        m_vramBar = new UsageBar(roles, this);
        m_vramBar->setAccessibleName(tr("Video memory in use"));
        gpu->addWidget(m_vramBar);
        gpu->addStretch(1);
        columns->addWidget(gpu->parentWidget(), 1);
    }

    temperatureCard(layout);

    QVBoxLayout *disks = card(tr("Disks"), m_diskSummary);
    m_disks = new QVBoxLayout;
    m_disks->setSpacing(ui::rem(0.4));
    disks->addLayout(m_disks);
    layout->addWidget(disks->parentWidget());

    connect(&m_timer, &QTimer::timeout, this, &Page::refresh);
    m_timer.start(kIntervalMs);
    refresh();
    // The first reading has nothing to compare processor times with.
    QTimer::singleShot(500, this, &Page::refresh);
}

/// Lays out the processor and the card side by side and the drives below.
void Page::temperatureCard(QVBoxLayout *layout)
{
    m_cpuSensor = findCpuSensor();
    if (!m_gpuPath.isEmpty())
        m_gpuSensors = findGpuSensors(m_gpuPath);
    m_drives = findDrives();
    if (m_cpuSensor.isEmpty() && m_gpuSensors.edge.isEmpty() && m_drives.isEmpty())
        return;

    QLabel *summary = nullptr;
    QVBoxLayout *section = card(tr("Temperatures"), summary);
    auto *columns = new QHBoxLayout;
    columns->setSpacing(ui::rem(1.2));
    section->addLayout(columns);
    const auto column = [&](const QString &name, const QString &description, QLabel *&value, HistoryChart *&chart) {
        auto *box = new QVBoxLayout;
        box->setSpacing(ui::rem(0.25));
        auto *line = new QHBoxLayout;
        line->addWidget(muted(name, section->parentWidget()), 1);
        value = new QLabel(section->parentWidget());
        line->addWidget(value);
        box->addLayout(line);
        chart = new HistoryChart(m_roles, section->parentWidget());
        chart->setAccessibleName(description);
        box->addWidget(chart);
        columns->addLayout(box, 1);
        return box;
    };
    if (!m_cpuSensor.isEmpty()) {
        column(tr("CPU · last 5 minutes, 0–100 °C"), tr("CPU temperature, last 5 minutes"), m_cpuTemperature,
               m_cpuTemperatureChart)
            ->addStretch(1);
    }
    if (!m_gpuSensors.edge.isEmpty()) {
        QVBoxLayout *box = column(tr("GPU · last 5 minutes, 0–100 °C"), tr("GPU temperature, last 5 minutes"),
                                  m_gpuTemperature, m_gpuTemperatureChart);
        m_gpuTemperatureDetail = muted(QString(), section->parentWidget());
        m_gpuTemperatureDetail->setWordWrap(true);
        box->addWidget(m_gpuTemperatureDetail);
    }
    for (const DriveSensor &drive : std::as_const(m_drives)) {
        auto *line = new QHBoxLayout;
        auto *name = new ui::ElidedLabel(section->parentWidget());
        name->setFullText(drive.name);
        auto *value = new QLabel(section->parentWidget());
        line->addWidget(name, 1);
        line->addWidget(value);
        section->addLayout(line);
        m_driveTemperatures.append(value);
    }
    layout->addWidget(section->parentWidget());
}

/// Reads the current values; the graphs come from the shared history.
void Page::refreshTemperatures(const State &state, const QList<qint64> &times, const Preferences &preferences)
{
    const auto show = [&](QLabel *label, HistoryChart *chart, int Sample::*field, int warning, int critical) {
        const int value = state.history.isEmpty() ? -1 : state.history.constLast().*field;
        grade(label, value < 0 ? QStringLiteral("—") : tr("%1 °C").arg(value), loadSeverity(value, warning, critical));
        QList<double> values;
        for (const Sample &sample : state.history)
            values.append(sample.*field);
        chart->setValues(times, values);
    };
    if (m_cpuTemperature)
        show(m_cpuTemperature, m_cpuTemperatureChart, &Sample::cpuTemperature, preferences.cpuTemperatureWarning,
             preferences.cpuTemperatureCritical);
    if (m_gpuTemperature) {
        show(m_gpuTemperature, m_gpuTemperatureChart, &Sample::gpuTemperature, preferences.gpuTemperatureWarning,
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
        m_gpuTemperatureDetail->setText(parts.join(QStringLiteral(" · ")));
    }
    for (qsizetype i = 0; i < m_drives.size(); ++i) {
        const int value = readTemperature(m_drives[i].path);
        m_driveTemperatures[i]->setText(value < 0 ? QStringLiteral("—") : tr("%1 °C").arg(value));
    }
}

/// Creates a card with its title row.
QVBoxLayout *Page::card(const QString &title, QLabel *&summary)
{
    auto *frame = new QFrame(this);
    frame->setProperty("section", true);
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(ui::rem(0.9), ui::rem(0.6), ui::rem(0.9), ui::rem(0.7));
    layout->setSpacing(ui::rem(0.35));
    auto *top = new QHBoxLayout;
    auto *label = new QLabel(title, frame);
    label->setProperty("textRole", "section");
    summary = new QLabel(frame);
    top->addWidget(label, 1);
    top->addWidget(summary);
    layout->addLayout(top);
    return layout;
}

/// Adds a heading and fixed rows, so the popup does not change size while it is open.
QList<Page::ProcessRow> Page::processList(QVBoxLayout *card, const QString &title)
{
    card->addWidget(muted(title, card->parentWidget()));
    QList<ProcessRow> rows;
    for (qsizetype i = 0; i < kTopCount; ++i) {
        auto *line = new QHBoxLayout;
        const ProcessRow row{new ui::ElidedLabel(card->parentWidget()), new QLabel(card->parentWidget())};
        line->addWidget(row.name, 1);
        line->addWidget(row.value);
        card->addLayout(line);
        rows.append(row);
    }
    return rows;
}

/// Adds the word for a severity, so the state does not depend on colour.
QColor Page::grade(QLabel *label, const QString &text, Severity severity, bool space)
{
    // Readable on the surface of dark and light palettes.
    const QColor color = severity == Severity::Critical ? QColor(m_roles.dark ? 0xfb4934 : 0x9d0006)
                         : severity == Severity::Warning ? QColor(m_roles.dark ? 0xfabd2f : 0x8a5a00)
                                                         : m_roles.primary;
    const QString word = severity == Severity::Critical ? (space ? tr("almost full") : tr("critical"))
                                                        : (space ? tr("little space") : tr("high"));
    label->setText(severity == Severity::Normal ? text : QStringLiteral("%1 · %2").arg(text, word));
    label->setStyleSheet(severity == Severity::Normal ? QString() : QStringLiteral("color: %1;").arg(color.name()));
    return color;
}

/// Reads the shared history, memory, filesystems and processes.
void Page::refresh()
{
    const Preferences preferences = loadPreferences();
    const State state = sys::refresh();
    QList<qint64> times;
    QList<double> cpu, memory;
    for (const Sample &sample : state.history) {
        times.append(sample.time);
        cpu.append(sample.cpu);
        memory.append(sample.memory);
    }

    const int load = state.history.isEmpty() ? 0 : state.history.constLast().cpu;
    grade(m_cpu, QStringLiteral("%1%").arg(load), loadSeverity(load, preferences.cpuWarning, preferences.cpuCritical));
    m_cpuChart->setValues(times, cpu);
    m_threads->setValues(state.threads);

    const Memory info = parseMemory(readFile(QStringLiteral("/proc/meminfo")));
    const int used = memoryPercent(info);
    grade(m_memory, QStringLiteral("%1%").arg(used), loadSeverity(used, preferences.memoryWarning, preferences.memoryCritical));
    m_memoryChart->setValues(times, memory);
    m_memoryDetail->setText(tr("Used %1 of %2 · cache %3").arg(core::bytes(info.total - info.available),
                                                               core::bytes(info.total), core::bytes(info.cache))
                            + QLatin1Char('\n')
                            + tr("Available %1 · swap %2 of %3").arg(core::bytes(info.available),
                                                                     core::bytes(info.swapTotal - info.swapFree),
                                                                     core::bytes(info.swapTotal)));

    if (m_gpu) {
        const int busy = state.history.isEmpty() ? -1 : state.history.constLast().gpu;
        grade(m_gpu, busy < 0 ? QStringLiteral("—") : QStringLiteral("%1%").arg(busy),
              loadSeverity(busy, preferences.gpuWarning, preferences.gpuCritical));
        QList<double> gpu;
        for (const Sample &sample : state.history)
            gpu.append(qMax(0, sample.gpu));
        m_gpuChart->setValues(times, gpu);
        const qint64 total = readNumber(m_gpuPath + QStringLiteral("/mem_info_vram_total"));
        const qint64 taken = readNumber(m_gpuPath + QStringLiteral("/mem_info_vram_used"));
        const bool known = total > 0 && taken >= 0;
        m_vramDetail->setText(known ? tr("Video memory: %1 of %2").arg(core::bytes(taken), core::bytes(total))
                                    : tr("Video memory is not reported"));
        m_vramBar->setVisible(known);
        if (known)
            m_vramBar->setValues(static_cast<int>(100 * taken / total), m_roles.primary);
    }

    refreshTemperatures(state, times, preferences);
    refreshDisks();
    const Top top = m_processes.sample(kTopCount);
    const auto fill = [](const QList<ProcessRow> &rows, const QList<Consumer> &list, auto format) {
        for (qsizetype i = 0; i < rows.size(); ++i) {
            static_cast<ui::ElidedLabel *>(rows[i].name)->setFullText(i < list.size() ? list[i].name : QStringLiteral("…"));
            rows[i].value->setText(i < list.size() ? format(list[i]) : QString());
        }
    };
    fill(m_topCpu, top.cpu, [](const Consumer &c) { return QStringLiteral("%1%").arg(QLocale().toString(c.cpu, 'f', 1)); });
    fill(m_topMemory, top.memory, [](const Consumer &c) { return core::bytes(c.memory); });
}

/// Shows one row per filesystem.
void Page::refreshDisks()
{
    const Preferences preferences = loadPreferences();
    const QList<Mount> mounts = parseMounts(readFile(QStringLiteral("/proc/self/mounts")), preferences.showBoot);
    QStringList paths;
    for (const Mount &mount : mounts)
        paths.append(mount.path);

    if (paths != m_mounts) {
        m_mounts = paths;
        m_diskRows.clear();
        while (QLayoutItem *item = m_disks->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        for (const QString &path : std::as_const(paths)) {
            auto *widget = new QWidget(this);
            auto *column = new QVBoxLayout(widget);
            column->setContentsMargins(0, 0, 0, 0);
            column->setSpacing(ui::rem(0.15));
            auto *line = new QHBoxLayout;
            auto *name = new ui::ElidedLabel(widget);
            name->setFullText(path);
            auto *value = new QLabel(widget);
            line->addWidget(name, 1);
            line->addWidget(value);
            column->addLayout(line);
            auto *bar = new UsageBar(m_roles, widget);
            column->addWidget(bar);
            m_disks->addWidget(widget);
            m_diskRows.append({value, bar});
        }
    }

    for (qsizetype i = 0; i < m_diskRows.size(); ++i) {
        const QStorageInfo disk(m_mounts[i]);
        const int free = freePercent(disk.bytesTotal(), disk.bytesFree());
        const QString text = tr("%1 free of %2 · %3% used")
                                 .arg(core::bytes(disk.bytesFree()), core::bytes(disk.bytesTotal()))
                                 .arg(free < 0 ? 0 : 100 - free);
        const QColor color = grade(m_diskRows[i].value, text,
                                   spaceSeverity(free, preferences.diskWarning, preferences.diskCritical), true);
        m_diskRows[i].bar->setValues(free < 0 ? 0 : 100 - free, color);
        m_diskRows[i].bar->setAccessibleName(tr("%1: %2").arg(m_mounts[i], text));
    }
}

}  // namespace sys
