#include "modules/system/settings_section.h"

#include "modules/system/preferences.h"
#include "modules/system/sampler.h"

#include <QCoreApplication>
#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>

#include <functional>

namespace sys {
namespace {

/// Adds a drop-down to a grid cell; choosing an item stores it and rebuilds the page.
void addCell(popup::SettingsView &view, QGridLayout *grid, int row, int column, const QString &name,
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

}  // namespace

/// Adds the disk shown on the bar, the boot partitions and the thresholds.
void addSettingsSection(popup::SettingsView &view)
{
    const Preferences stored = loadPreferences();
    QVBoxLayout *section = view.addSection(QCoreApplication::translate("sys::Settings", "System"));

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

    view.addChoice(section, QCoreApplication::translate("sys::Settings", "Boot partitions in the list"), {QCoreApplication::translate("sys::Settings", "Hidden"), QCoreApplication::translate("sys::Settings", "Shown")}, stored.showBoot ? 1 : 0,
                   [](int i) {
                       Preferences p = loadPreferences();
                       p.showBoot = i == 1;
                       savePreferences(p);
                   });

    auto *grid = new QGridLayout;
    section->addLayout(grid);
    addLabel(grid, 0, 0, QCoreApplication::translate("sys::Settings", "Thresholds"));
    addLabel(grid, 0, 1, QCoreApplication::translate("sys::Settings", "Warning"));
    addLabel(grid, 0, 2, QCoreApplication::translate("sys::Settings", "Critical"));

    // Offers steps of five and keeps a hand-written value selectable.
    // The other threshold of the pair follows when the choice would pass it.
    const auto threshold = [&view, grid](int row, int column, const QString &name, int current, int Preferences::*field,
                                         int Preferences::*partner, bool partnerAbove) {
        QList<int> values;
        for (int value = 5; value <= 95; value += 5)
            values.append(value);
        if (!values.contains(current)) {
            values.append(current);
            std::sort(values.begin(), values.end());
        }
        QStringList items;
        for (const int value : std::as_const(values))
            items.append(QStringLiteral("%1%").arg(value));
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
    addLabel(grid, 2, 0, QCoreApplication::translate("sys::Settings", "Memory used"));
    threshold(2, 1, QCoreApplication::translate("sys::Settings", "Memory warning"), stored.memoryWarning, &Preferences::memoryWarning,
              &Preferences::memoryCritical, true);
    threshold(2, 2, QCoreApplication::translate("sys::Settings", "Memory critical"), stored.memoryCritical, &Preferences::memoryCritical,
              &Preferences::memoryWarning, false);
    addLabel(grid, 3, 0, QCoreApplication::translate("sys::Settings", "Disk free"));
    threshold(3, 1, QCoreApplication::translate("sys::Settings", "Disk warning"), stored.diskWarning, &Preferences::diskWarning,
              &Preferences::diskCritical, false);
    threshold(3, 2, QCoreApplication::translate("sys::Settings", "Disk critical"), stored.diskCritical, &Preferences::diskCritical,
              &Preferences::diskWarning, true);
}

}  // namespace sys
