#include "modules/time/holidays.h"

#include <KHolidays/HolidayRegion>

#include <algorithm>

namespace clk {

/// Spreads holidays of several days over each of them.
QMap<QDate, QList<Holiday>> holidaysBetween(const QStringList &regions, const QDate &first, const QDate &last,
                                            bool observances)
{
    QMap<QDate, QList<Holiday>> days;
    for (const QString &code : regions) {
        const KHolidays::HolidayRegion region(code);
        if (!region.isValid())
            continue;
        const QString country = region.countryCode().section(QLatin1Char('-'), 0, 0).toUpper();
        const auto found = region.rawHolidays(first, last);
        for (const KHolidays::Holiday &holiday : found) {
            const bool dayOff = holiday.dayType() == KHolidays::Holiday::NonWorkday;
            if (!dayOff && !observances)
                continue;
            const QDate end = std::min(holiday.observedEndDate(), last);
            for (QDate day = std::max(holiday.observedStartDate(), first); day <= end; day = day.addDays(1)) {
                QList<Holiday> &list = days[day];
                // Calendars of one country in two languages would repeat the same line.
                const bool known = std::any_of(list.cbegin(), list.cend(), [&](const Holiday &other) {
                    return other.name == holiday.name() && other.country == country;
                });
                if (!known)
                    list.append({holiday.name(), country, dayOff});
            }
        }
    }
    return days;
}

/// Lists the calendars.
QStringList holidayRegions()
{
    return KHolidays::HolidayRegion::regionCodes();
}

/// Names a calendar.
QString holidayRegionTitle(const QString &code)
{
    const QString name = KHolidays::HolidayRegion::name(code);
    return name.isEmpty() ? code : QStringLiteral("%1 (%2)").arg(name, code);
}

}  // namespace clk
