#include "modules/system/settings_section.h"

#include "core/widgets.h"
#include "modules/system/preferences.h"
#include "modules/system/sampler.h"

#include <QCoreApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include <functional>

namespace sys {
namespace {

/// Adds a drop-down to a grid cell; choosing an item stores it and rebuilds the form.
void addCell(ui::SettingsForm &view, QGridLayout *grid, int row, int column, const QString &name,
             const QStringList &items, int current, std::function<void(Preferences &, int)> assign)
{
    auto *box = new ui::Dropdown(view.roles(), grid->parentWidget());
    box->setMinimumContentsLength(3);
    box->addItems(items);
    box->setCurrentIndex(current);
    box->setAccessibleName(name);
    box->setToolTip(name);
    grid->addWidget(box, row, column);
    QObject::connect(box, &QComboBox::activated, &view, [&view, assign](int index) {
        Preferences preferences = loadPreferences();
        assign(preferences, index);
        savePreferences(preferences);
        emit view.preferencesChanged();
    });
}

/// Adds a secondary label to a grid cell.
void addLabel(QGridLayout *grid, int row, int column, const QString &value)
{
    auto *label = new QLabel(value, grid->parentWidget());
    label->setProperty("textRole", "muted");
    grid->addWidget(label, row, column);
}

/// Adds a card with the column titles of the thresholds and returns its grid.
QGridLayout *thresholdGrid(ui::SettingsForm &view)
{
    auto *grid = new QGridLayout;
    view.addSection()->addLayout(grid);
    addLabel(grid, 0, 0, QCoreApplication::translate("sys::Settings", "Thresholds"));
    addLabel(grid, 0, 1, QCoreApplication::translate("sys::Settings", "Warning"));
    addLabel(grid, 0, 2, QCoreApplication::translate("sys::Settings", "Critical"));
    return grid;
}

/// Adds a threshold that offers steps of five up to the maximum and keeps a hand-written value
/// selectable. The other threshold of the pair follows when the choice would pass it.
void addThreshold(ui::SettingsForm &view, QGridLayout *grid, int row, int column, const QString &name, int current,
                  int Preferences::*field, int Preferences::*partner, bool partnerAbove,
                  const QString &unit = QStringLiteral("%"), int maximum = 95)
{
    QList<int> values;
    for (int value = 5; value <= maximum; value += 5)
        values.append(value);
    if (!values.contains(current)) {
        values.append(current);
        std::sort(values.begin(), values.end());
    }
    QStringList items;
    for (const int value : std::as_const(values))
        items.append(QStringLiteral("%1%2").arg(value).arg(unit));
    addCell(view, grid, row, column, name, items, static_cast<int>(values.indexOf(current)),
            [values, field, partner, partnerAbove](Preferences &p, int i) {
                p.*field = values.value(i);
                p.*partner = partnerAbove ? std::max(p.*partner, p.*field) : std::min(p.*partner, p.*field);
            });
}

/// Adds the choice of what the bar shows.
void barSection(ui::SettingsForm &view, const Preferences &stored, bool hasGpu)
{
    QVBoxLayout *section = view.addSection(QCoreApplication::translate("sys::Settings", "Show in the bar"));
    // Two to a row, so translated names fit a narrow popup.
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(ui::rem(1));
    section->addLayout(grid);
    auto place = [grid, count = 0](QCheckBox *box) mutable {
        grid->addWidget(box, count / 2, count % 2);
        ++count;
    };
    const QList<QByteArray> visible =
        barResources(stored.barCpu, stored.barGpu, stored.barMemory, stored.barDisk, hasGpu);
    const auto toggle = [&](const QByteArray &resource, const QString &name, bool Preferences::*field) {
        auto *box = new ui::CheckBox(view.roles(), name, section->parentWidget());
        box->setChecked(visible.contains(resource));
        // The last one stays, because the popup opens from the bar.
        box->setEnabled(!box->isChecked() || visible.size() > 1);
        place(box);
        QObject::connect(box, &QCheckBox::clicked, &view, [&view, field](bool checked) {
            Preferences preferences = loadPreferences();
            preferences.*field = checked;
            savePreferences(preferences);
            emit view.preferencesChanged();
        });
    };
    toggle("cpu", QCoreApplication::translate("sys::Settings", "CPU"), &Preferences::barCpu);
    toggle("memory", QCoreApplication::translate("sys::Settings", "Memory"), &Preferences::barMemory);
    if (hasGpu)
        toggle("gpu", QCoreApplication::translate("sys::Settings", "GPU"), &Preferences::barGpu);
    toggle("disk", QCoreApplication::translate("sys::Settings", "Disk"), &Preferences::barDisk);
    if (visible.size() == 1)
        view.addNote(section, QCoreApplication::translate("sys::Settings", "One item stays: the popup opens from it."));
}

/// Fills the form with the bar items, the disks and the load thresholds.
void build(ui::SettingsForm &view)
{
    const Preferences stored = loadPreferences();
    const bool hasGpu = !findGpu().isEmpty();
    barSection(view, stored, hasGpu);
    QVBoxLayout *section = view.addSection(QCoreApplication::translate("sys::Settings", "Disks"));

    // The stored mount stays in the list while it is absent, so it is not replaced silently.
    QStringList mounts;
    for (const Mount &mount : parseMounts(readFile(QStringLiteral("/proc/self/mounts")), true))
        mounts.append(mount.path);
    if (!mounts.contains(stored.diskMount))
        mounts.prepend(stored.diskMount);

    QWidget *frame = section->parentWidget();
    auto *disk = new QGridLayout;
    section->addLayout(disk);
    // The grid needs its parent before the cells are created.
    auto *diskTitle = new QLabel(QCoreApplication::translate("sys::Settings", "Disk in the bar"), frame);
    diskTitle->setProperty("textRole", "muted");
    disk->addWidget(diskTitle, 0, 0, 1, 2);
    addCell(view, disk, 1, 0, QCoreApplication::translate("sys::Settings", "Disk in the bar"), mounts, static_cast<int>(mounts.indexOf(stored.diskMount)),
            [mounts](Preferences &p, int i) { p.diskMount = mounts.value(i, p.diskMount); });
    addCell(view, disk, 1, 1, QCoreApplication::translate("sys::Settings", "Value in the bar"), {QCoreApplication::translate("sys::Settings", "Free"), QCoreApplication::translate("sys::Settings", "Used")}, static_cast<int>(stored.diskMetric),
            [](Preferences &p, int i) { p.diskMetric = static_cast<DiskMetric>(i); });

    view.addChoice(section, QCoreApplication::translate("sys::Settings", "Boot partitions in the disk list"), {QCoreApplication::translate("sys::Settings", "Hidden"), QCoreApplication::translate("sys::Settings", "Shown")}, stored.showBoot ? 1 : 0,
                   [](int i) {
                       Preferences p = loadPreferences();
                       p.showBoot = i == 1;
                       savePreferences(p);
                   });

    QGridLayout *grid = thresholdGrid(view);
    addLabel(grid, 1, 0, QCoreApplication::translate("sys::Settings", "CPU load"));
    addThreshold(view, grid, 1, 1, QCoreApplication::translate("sys::Settings", "CPU warning"), stored.cpuWarning, &Preferences::cpuWarning,
              &Preferences::cpuCritical, true);
    addThreshold(view, grid, 1, 2, QCoreApplication::translate("sys::Settings", "CPU critical"), stored.cpuCritical, &Preferences::cpuCritical,
              &Preferences::cpuWarning, false);
    if (hasGpu) {
        addLabel(grid, 2, 0, QCoreApplication::translate("sys::Settings", "GPU load"));
        addThreshold(view, grid, 2, 1, QCoreApplication::translate("sys::Settings", "GPU warning"), stored.gpuWarning, &Preferences::gpuWarning,
                  &Preferences::gpuCritical, true);
        addThreshold(view, grid, 2, 2, QCoreApplication::translate("sys::Settings", "GPU critical"), stored.gpuCritical,
                  &Preferences::gpuCritical, &Preferences::gpuWarning, false);
    }
    addLabel(grid, 3, 0, QCoreApplication::translate("sys::Settings", "Memory used"));
    addThreshold(view, grid, 3, 1, QCoreApplication::translate("sys::Settings", "Memory warning"), stored.memoryWarning, &Preferences::memoryWarning,
              &Preferences::memoryCritical, true);
    addThreshold(view, grid, 3, 2, QCoreApplication::translate("sys::Settings", "Memory critical"), stored.memoryCritical, &Preferences::memoryCritical,
              &Preferences::memoryWarning, false);
    addLabel(grid, 4, 0, QCoreApplication::translate("sys::Settings", "Disk free"));
    addThreshold(view, grid, 4, 1, QCoreApplication::translate("sys::Settings", "Disk warning"), stored.diskWarning, &Preferences::diskWarning,
              &Preferences::diskCritical, false);
    addThreshold(view, grid, 4, 2, QCoreApplication::translate("sys::Settings", "Disk critical"), stored.diskCritical, &Preferences::diskCritical,
              &Preferences::diskWarning, true);
}

/// Fills the form with the temperatures in the bar and their thresholds.
void buildTemperature(ui::SettingsForm &view)
{
    const Preferences stored = loadPreferences();
    QVBoxLayout *bar = view.addSection(QCoreApplication::translate("sys::Settings", "Show in the bar"));
    const QString name = QCoreApplication::translate("sys::Settings", "Temperatures");
    auto *box = new ui::CheckBox(view.roles(), name, bar->parentWidget());
    box->setChecked(stored.barTemperature);
    bar->addWidget(box);
    QObject::connect(box, &QCheckBox::clicked, &view, [&view](bool checked) {
        Preferences preferences = loadPreferences();
        preferences.barTemperature = checked;
        savePreferences(preferences);
        emit view.preferencesChanged();
    });

    QGridLayout *grid = thresholdGrid(view);
    const QString celsius = QStringLiteral(" °C");
    const QString gpu = findGpu();
    if (!findCpuSensor().isEmpty()) {
        addLabel(grid, 1, 0, QCoreApplication::translate("sys::Settings", "CPU"));
        addThreshold(view, grid, 1, 1, QCoreApplication::translate("sys::Settings", "CPU temperature warning"), stored.cpuTemperatureWarning,
                  &Preferences::cpuTemperatureWarning, &Preferences::cpuTemperatureCritical, true, celsius, 105);
        addThreshold(view, grid, 1, 2, QCoreApplication::translate("sys::Settings", "CPU temperature critical"), stored.cpuTemperatureCritical,
                  &Preferences::cpuTemperatureCritical, &Preferences::cpuTemperatureWarning, false, celsius, 105);
    }
    if (!gpu.isEmpty() && !findGpuSensors(gpu).edge.isEmpty()) {
        addLabel(grid, 2, 0, QCoreApplication::translate("sys::Settings", "GPU"));
        addThreshold(view, grid, 2, 1, QCoreApplication::translate("sys::Settings", "GPU temperature warning"), stored.gpuTemperatureWarning,
                  &Preferences::gpuTemperatureWarning, &Preferences::gpuTemperatureCritical, true, celsius, 105);
        addThreshold(view, grid, 2, 2, QCoreApplication::translate("sys::Settings", "GPU temperature critical"), stored.gpuTemperatureCritical,
                  &Preferences::gpuTemperatureCritical, &Preferences::gpuTemperatureWarning, false, celsius, 105);
    }
}

}  // namespace

/// Returns the "System" section.
ui::SettingsTab settingsTab()
{
    return {"system", [] { return QCoreApplication::translate("sys::Settings", "System"); }, build, QStringLiteral("Cpu")};
}

/// Returns the "Temperatures" section.
ui::SettingsTab temperatureSettingsTab()
{
    return {"temperature", [] { return QCoreApplication::translate("sys::Settings", "Temperatures"); }, buildTemperature,
            QStringLiteral("Temperature"), !hasTemperatureSensors()};
}

}  // namespace sys
