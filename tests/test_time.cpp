#include "modules/time/calendar.h"
#include "modules/time/holidays.h"

#include <QtTest>

/// Month grid, time zone differences and holidays.
class TestTime : public QObject {
    Q_OBJECT

private slots:
    /// The grid is six whole weeks from the chosen first day.
    void grid()
    {
        // December 2026 starts on a Tuesday.
        const QList<QDate> monday = clk::monthGrid(QDate(2026, 12, 10), Qt::Monday);
        QCOMPARE(monday.size(), clk::kGridDays);
        QCOMPARE(monday.first(), QDate(2026, 11, 30));
        QCOMPARE(clk::monthGrid(QDate(2026, 12, 1), Qt::Sunday).first(), QDate(2026, 11, 29));
        // A month that starts on the first day of the week has no leading days.
        QCOMPARE(clk::monthGrid(QDate(2027, 2, 1), Qt::Monday).first(), QDate(2027, 2, 1));
        QCOMPARE(clk::rowWeekNumber(QDate(2026, 12, 28)), 53);
        QCOMPARE(clk::rowWeekNumber(QDate(2027, 1, 3)), 1);
    }

    /// Differences follow daylight saving of both sides.
    void zones()
    {
        const QTimeZone budapest("Europe/Budapest");
        const QTimeZone moscow("Europe/Moscow");
        const QDateTime winter(QDate(2026, 12, 10), QTime(12, 0), budapest);
        const QDateTime summer(QDate(2026, 7, 10), QTime(12, 0), budapest);
        QCOMPARE(clk::offsetMinutes(winter, moscow), 120);
        QCOMPARE(clk::offsetMinutes(summer, moscow), 60);
        QCOMPARE(clk::offsetText(120), QStringLiteral("+2"));
        QCOMPARE(clk::offsetText(-210), QStringLiteral("−3:30"));
        QCOMPARE(clk::offsetText(0), QString());
        QCOMPARE(clk::zoneCity("America/Argentina/Buenos_Aires"), QStringLiteral("Buenos Aires"));
        QCOMPARE(clk::zoneAbbreviation(winter, "Europe/Moscow"), QStringLiteral("MSK"));
        QCOMPARE(clk::zoneAbbreviation(winter, "Asia/Dubai"), QStringLiteral("Dubai"));
    }

    /// The bar texts keep the format of the former script.
    void texts()
    {
        QCOMPARE(clk::dateText(QDate(2026, 12, 5), clk::DateFormat::MonthDay), QStringLiteral("Dec 05"));
        QCOMPARE(clk::timeText(QTime(14, 5), false), QStringLiteral("14:05"));
        QCOMPARE(clk::timeText(QTime(14, 5), true), QStringLiteral("2:05 PM"));
        QCOMPARE(clk::dayRanges({1, 2, 3, 4, 5, 6, 8}), QStringLiteral("1–6, 8"));
        QCOMPARE(clk::dayRanges({25}), QStringLiteral("25"));
    }

    /// Several calendars are merged and observances are left out unless asked for.
    void holidays()
    {
        const QStringList regions{QStringLiteral("hu_hu"), QStringLiteral("ru_ru"), QStringLiteral("no_such")};
        const auto off = clk::holidaysBetween(regions, QDate(2026, 12, 25), QDate(2027, 1, 7), false);
        const auto countries = [&off](const QDate &day) {
            QStringList result;
            for (const clk::Holiday &holiday : off.value(day))
                result.append(holiday.country);
            return result;
        };
        QCOMPARE(countries(QDate(2026, 12, 25)), QStringList{QStringLiteral("HU")});
        QCOMPARE(countries(QDate(2027, 1, 1)), (QStringList{QStringLiteral("HU"), QStringLiteral("RU")}));
        QCOMPARE(countries(QDate(2027, 1, 7)), QStringList{QStringLiteral("RU")});
        const auto all = clk::holidaysBetween(regions, QDate(2026, 12, 25), QDate(2027, 1, 7), true);
        QVERIFY(all.size() >= off.size());
    }
};

QTEST_GUILESS_MAIN(TestTime)
#include "test_time.moc"
