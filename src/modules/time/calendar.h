#pragma once

#include <QDate>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QTimeZone>

namespace clk {

/// How the bar writes the local date.
enum class DateFormat { MonthDay, DayMonth, WeekdayDayMonth, Numeric };

/// Number of days the month grid always shows, so it never changes its height.
inline constexpr int kGridDays = 42;

/// Returns six whole weeks starting on `firstDay` that cover the month of `month`.
QList<QDate> monthGrid(const QDate &month, Qt::DayOfWeek firstDay);
/// Returns the ISO week number of the grid row that starts at `rowStart`, taken from its Thursday.
int rowWeekNumber(const QDate &rowStart);
/// Writes the time as 24-hour "14:05" or 12-hour "2:05 PM".
QString timeText(const QTime &time, bool hour12);
/// Writes the date of the bar with English month and day names, as the bar always did.
QString dateText(const QDate &date, DateFormat format);
/// Writes ascending days of a month as "1–6, 8".
QString dayRanges(const QList<int> &days);
/// Returns how many minutes the zone is ahead of `now`'s own offset; negative when behind.
int offsetMinutes(const QDateTime &now, const QTimeZone &zone);
/// Writes a signed difference as "+2", "−3:30"; zero gives an empty string.
QString offsetText(int minutes);
/// Returns the city of an IANA id: "America/New_York" gives "New York".
QString zoneCity(const QByteArray &id);
/// Returns the short name of the zone at `now`, such as "MSK"; the city when the zone has only a
/// numeric one.
QString zoneAbbreviation(const QDateTime &now, const QByteArray &id);

}  // namespace clk
