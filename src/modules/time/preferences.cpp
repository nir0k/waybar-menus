#include "modules/time/preferences.h"

#include "core/settings.h"
#include "core/stored_enum.h"

#include <QLocale>
#include <QSettings>

namespace clk {
namespace {

// Stored names, indexed by the enumerator they describe.
const QStringList kDateFormats{"month-day", "day-month", "weekday", "numeric"};
const QStringList kWeekStarts{"system", "monday", "sunday"};

}  // namespace

/// Reads the preferences.
Preferences loadPreferences()
{
    const QSettings file(settings::filePath(), QSettings::IniFormat);
    const Preferences d;
    return {file.value("time/second-zone").toString().toLatin1(),
            file.value("time/second-label").toString(),
            file.value("time/bar-second", d.barSecond).toBool(),
            file.value("time/zones").toStringList(),
            settings::readEnum<DateFormat>(file, "time/date-format", kDateFormats),
            file.value("time/hour12", d.hour12).toBool(),
            settings::readEnum<WeekStart>(file, "time/week-start", kWeekStarts),
            file.value("time/week-numbers", d.weekNumbers).toBool(),
            file.value("time/holiday-regions").toStringList(),
            file.value("time/observances", d.observances).toBool()};
}

/// Writes the preferences.
void savePreferences(const Preferences &p)
{
    QSettings file(settings::filePath(), QSettings::IniFormat);
    file.setValue("time/second-zone", QString::fromLatin1(p.secondZone));
    file.setValue("time/second-label", p.secondLabel);
    file.setValue("time/bar-second", p.barSecond);
    file.setValue("time/zones", p.zones);
    file.setValue("time/date-format", kDateFormats[static_cast<int>(p.dateFormat)]);
    file.setValue("time/hour12", p.hour12);
    file.setValue("time/week-start", kWeekStarts[static_cast<int>(p.weekStart)]);
    file.setValue("time/week-numbers", p.weekNumbers);
    file.setValue("time/holiday-regions", p.regions);
    file.setValue("time/observances", p.observances);
}

/// Follows the system locale, whatever the interface language, unless a day was chosen.
Qt::DayOfWeek firstDay(WeekStart weekStart)
{
    if (weekStart == WeekStart::System)
        return QLocale::system().firstDayOfWeek();
    return weekStart == WeekStart::Sunday ? Qt::Sunday : Qt::Monday;
}

}  // namespace clk
