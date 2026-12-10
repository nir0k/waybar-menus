#include "modules/system/settings_section.h"

#include "modules/system/preferences.h"
#include "modules/system/sampler.h"

#include <QCheckBox>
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
    box->setMinimumContentsLength(4);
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

/// Adds the choice of what the bar shows.
void barSection(ui::SettingsForm &view, const Preferences &stored, bool hasGpu)
{
    QVBoxLayout *section = view.addSection(QCoreApplication::translate("sys::Settings", "Show in the bar"));
    // Three to a row, so translated names are not cut off.
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(ui::rem(1));
    section->addLayout(grid);
    auto place = [grid, count = 0](QCheckBox *box) mutable {
        grid->addWidget(box, count / 3, count % 3);
        ++count;
    };
    const QList<QByteArray> visible =
        barResources(stored.barCpu, stored.barGpu, stored.barMemory, stored.barDisk, hasGpu);
    const auto toggle = [&](const QByteArray &resource, const QString &name, bool Preferences::*field) {
        auto *box = new QCheckBox(name, section->parentWidget());
        box->setAccessibleName(name);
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
    // The temperatures are a block of their own, so the popup does not depend on them.
    const QString gpu = findGpu();
    if (!findCpuSensor().isEmpty() || (!gpu.isEmpty() && !findGpuSensors(gpu).edge.isEmpty())) {
        const QString name = QCoreApplication::translate("sys::Settings", "Temperature");
        auto *box = new QCheckBox(name, section->parentWidget());
        box->setAccessibleName(name);
        box->setChecked(stored.barTemperature);
        place(box);
        QObject::connect(box, &QCheckBox::clicked, &view, [&view](bool checked) {
            Preferences preferences = loadPreferences();
            preferences.barTemperature = checked;
            savePreferences(preferences);
            emit view.preferencesChanged();
        });
    }
    if (visible.size() == 1)
        view.addNote(section, QCoreApplication::translate("sys::Settings", "One item stays: the popup opens from it."));
}

/// Fills the form with the disk shown on the bar, the boot partitions and the thresholds.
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

    auto *grid = new QGridLayout;
    view.addSection()->addLayout(grid);
    addLabel(grid, 0, 0, QCoreApplication::translate("sys::Settings", "Thresholds"));
    addLabel(grid, 0, 1, QCoreApplication::translate("sys::Settings", "Warning"));
    addLabel(grid, 0, 2, QCoreApplication::translate("sys::Settings", "Critical"));

    // Offers steps of five up to the maximum and keeps a hand-written value selectable.
    // The other threshold of the pair follows when the choice would pass it.
    const auto threshold = [&view, grid](int row, int column, const QString &name, int current, int Preferences::*field,
                                         int Preferences::*partner, bool partnerAbove, const QString &unit = QStringLiteral("%"),
                                         int maximum = 95) {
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
    };
    addLabel(grid, 1, 0, QCoreApplication::translate("sys::Settings", "CPU load"));
    threshold(1, 1, QCoreApplication::translate("sys::Settings", "CPU warning"), stored.cpuWarning, &Preferences::cpuWarning,
              &Preferences::cpuCritical, true);
    threshold(1, 2, QCoreApplication::translate("sys::Settings", "CPU critical"), stored.cpuCritical, &Preferences::cpuCritical,
              &Preferences::cpuWarning, false);
    if (hasGpu) {
        addLabel(grid, 2, 0, QCoreApplication::translate("sys::Settings", "GPU load"));
        threshold(2, 1, QCoreApplication::translate("sys::Settings", "GPU warning"), stored.gpuWarning, &Preferences::gpuWarning,
                  &Preferences::gpuCritical, true);
        threshold(2, 2, QCoreApplication::translate("sys::Settings", "GPU critical"), stored.gpuCritical,
                  &Preferences::gpuCritical, &Preferences::gpuWarning, false);
    }
    addLabel(grid, 3, 0, QCoreApplication::translate("sys::Settings", "Memory used"));
    threshold(3, 1, QCoreApplication::translate("sys::Settings", "Memory warning"), stored.memoryWarning, &Preferences::memoryWarning,
              &Preferences::memoryCritical, true);
    threshold(3, 2, QCoreApplication::translate("sys::Settings", "Memory critical"), stored.memoryCritical, &Preferences::memoryCritical,
              &Preferences::memoryWarning, false);
    addLabel(grid, 4, 0, QCoreApplication::translate("sys::Settings", "Disk free"));
    threshold(4, 1, QCoreApplication::translate("sys::Settings", "Disk warning"), stored.diskWarning, &Preferences::diskWarning,
              &Preferences::diskCritical, false);
    threshold(4, 2, QCoreApplication::translate("sys::Settings", "Disk critical"), stored.diskCritical, &Preferences::diskCritical,
              &Preferences::diskWarning, true);
    const QString celsius = QStringLiteral(" °C");
    if (!findCpuSensor().isEmpty()) {
        addLabel(grid, 5, 0, QCoreApplication::translate("sys::Settings", "CPU temperature"));
        threshold(5, 1, QCoreApplication::translate("sys::Settings", "CPU temperature warning"), stored.cpuTemperatureWarning,
                  &Preferences::cpuTemperatureWarning, &Preferences::cpuTemperatureCritical, true, celsius, 105);
        threshold(5, 2, QCoreApplication::translate("sys::Settings", "CPU temperature critical"), stored.cpuTemperatureCritical,
                  &Preferences::cpuTemperatureCritical, &Preferences::cpuTemperatureWarning, false, celsius, 105);
    }
    if (hasGpu && !findGpuSensors(findGpu()).edge.isEmpty()) {
        addLabel(grid, 6, 0, QCoreApplication::translate("sys::Settings", "GPU temperature"));
        threshold(6, 1, QCoreApplication::translate("sys::Settings", "GPU temperature warning"), stored.gpuTemperatureWarning,
                  &Preferences::gpuTemperatureWarning, &Preferences::gpuTemperatureCritical, true, celsius, 105);
        threshold(6, 2, QCoreApplication::translate("sys::Settings", "GPU temperature critical"), stored.gpuTemperatureCritical,
                  &Preferences::gpuTemperatureCritical, &Preferences::gpuTemperatureWarning, false, celsius, 105);
    }
}

}  // namespace

/// Returns the "CPU, memory, disk" tab.
ui::SettingsTab settingsTab()
{
    return {"system", [] { return QCoreApplication::translate("sys::Settings", "CPU, memory, disk"); }, build};
}

}  // namespace sys
