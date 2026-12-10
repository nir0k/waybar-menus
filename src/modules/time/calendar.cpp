#include "modules/time/calendar.h"

#include <QLocale>

namespace clk {

/// Starts at the last `firstDay` on or before the first of the month.
QList<QDate> monthGrid(const QDate &month, Qt::DayOfWeek firstDay)
{
    const QDate first(month.year(), month.month(), 1);
    const QDate start = first.addDays(-((first.dayOfWeek() - firstDay + 7) % 7));
    QList<QDate> days;
    days.reserve(kGridDays);
    for (int i = 0; i < kGridDays; ++i)
        days.append(start.addDays(i));
    return days;
}

/// Looks for the Thursday of the row, which decides the ISO week.
int rowWeekNumber(const QDate &rowStart)
{
    return rowStart.addDays((Qt::Thursday - rowStart.dayOfWeek() + 7) % 7).weekNumber();
}

/// Writes the time.
QString timeText(const QTime &time, bool hour12)
{
    return QLocale::c().toString(time, hour12 ? QStringLiteral("h:mm AP") : QStringLiteral("HH:mm"));
}

/// Writes the date in the chosen order.
QString dateText(const QDate &date, DateFormat format)
{
    static const char *const kFormats[] = {"MMM dd", "dd MMM", "ddd dd MMM", "dd.MM"};
    return QLocale::c().toString(date, QLatin1String(kFormats[static_cast<int>(format)]));
}

/// Joins runs of following days.
QString dayRanges(const QList<int> &days)
{
    QStringList ranges;
    for (qsizetype first = 0, last = 0; first < days.size(); first = ++last) {
        while (last + 1 < days.size() && days[last + 1] == days[last] + 1)
            ++last;
        ranges.append(first == last ? QString::number(days[first])
                                    : QStringLiteral("%1–%2").arg(days[first]).arg(days[last]));
    }
    return ranges.join(QStringLiteral(", "));
}

/// Compares the offsets at the same instant, so daylight saving of either side counts.
int offsetMinutes(const QDateTime &now, const QTimeZone &zone)
{
    return (zone.offsetFromUtc(now) - now.offsetFromUtc()) / 60;
}

/// Writes the hours, with the minutes only when there are some.
QString offsetText(int minutes)
{
    if (minutes == 0)
        return {};
    const int magnitude = qAbs(minutes);
    QString text = (minutes > 0 ? QStringLiteral("+") : QStringLiteral("−")) + QString::number(magnitude / 60);
    if (magnitude % 60)
        text += QStringLiteral(":%1").arg(magnitude % 60, 2, 10, QLatin1Char('0'));
    return text;
}

/// Takes the last part of the id.
QString zoneCity(const QByteArray &id)
{
    return QString::fromLatin1(id.mid(id.lastIndexOf('/') + 1)).replace(QLatin1Char('_'), QLatin1Char(' '));
}

/// Many zones have no letters, only "+04", which says nothing in the bar.
QString zoneAbbreviation(const QDateTime &now, const QByteArray &id)
{
    const QString name = QTimeZone(id).abbreviation(now);
    if (name.isEmpty() || !name.at(0).isLetter() || name.startsWith(QLatin1String("GMT+")) || name.startsWith(QLatin1String("GMT-")))
        return zoneCity(id);
    return name;
}

}  // namespace clk
