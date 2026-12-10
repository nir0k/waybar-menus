#pragma once

#include <QDate>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

namespace clk {

/// One holiday on one day.
struct Holiday {
    QString name;
    /// Country of the calendar it comes from, such as "HU".
    QString country;
    bool dayOff = false;
};

/// Returns the holidays of the calendars from `first` to `last`, by day. Unknown calendar codes
/// are skipped; without `observances` only the days off are returned.
QMap<QDate, QList<Holiday>> holidaysBetween(const QStringList &regions, const QDate &first, const QDate &last,
                                            bool observances);
/// Returns the codes of all calendars the library has.
QStringList holidayRegions();
/// Returns the name of a calendar followed by its code, which tells apart calendars of one country.
QString holidayRegionTitle(const QString &code);

}  // namespace clk
