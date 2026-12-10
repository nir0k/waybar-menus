#pragma once

#include "modules/time/calendar.h"

#include <QByteArray>
#include <QStringList>

namespace clk {

/// First day of the week in the month grid.
enum class WeekStart { System, Monday, Sunday };

/// Preferences of the time module.
struct Preferences {
    /// IANA id of the second clock; empty for none.
    QByteArray secondZone;
    /// Name of the second clock; empty uses the abbreviation of the zone.
    QString secondLabel;
    bool barSecond = true;
    /// IANA ids listed in the popup besides the second clock.
    QStringList zones;
    DateFormat dateFormat = DateFormat::MonthDay;
    bool hour12 = false;
    WeekStart weekStart = WeekStart::System;
    bool weekNumbers = false;
    /// Codes of the holiday calendars.
    QStringList regions;
    /// Whether holidays that are working days are marked too.
    bool observances = false;
};

/// Reads the preferences; missing or unusable values fall back to the defaults.
Preferences loadPreferences();
/// Writes the preferences to the settings file.
void savePreferences(const Preferences &preferences);
/// Returns the day the weeks start on.
Qt::DayOfWeek firstDay(WeekStart weekStart);

}  // namespace clk
