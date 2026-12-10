#include "modules/time/bar.h"

#include "core/waybar.h"
#include "modules/time/preferences.h"

#include <QCoreApplication>
#include <QJsonObject>
#include <QLocale>
#include <QTimer>

namespace clk {
namespace {

/// How often the clock is read; a line is printed only when the minute or a setting changes.
constexpr int kPollMs = 1000;

/// Builds the module of one clock.
QJsonObject state(bool second)
{
    const Preferences preferences = loadPreferences();
    // Reading the clock each time follows suspend and a changed system time zone by itself.
    QDateTime now = QDateTime::currentDateTime();
    QString text;
    if (second) {
        const QTimeZone zone(preferences.secondZone);
        if (preferences.barSecond && !preferences.secondZone.isEmpty() && zone.isValid()) {
            const QString label = preferences.secondLabel.isEmpty() ? zoneAbbreviation(now, preferences.secondZone)
                                                                    : preferences.secondLabel;
            now = now.toTimeZone(zone);
            text = label + QLatin1Char(' ') + timeText(now.time(), preferences.hour12);
        }
    } else {
        text = dateText(now.date(), preferences.dateFormat) + QLatin1Char(' ') + timeText(now.time(), preferences.hour12);
    }
    // The label is typed by hand and waybar reads markup.
    return {{"text", text.toHtmlEscaped()},
            {"tooltip", text.isEmpty() ? QString() : QLocale().toString(now.date(), QLocale::LongFormat)},
            {"class", second ? "second" : "local"}};
}

}  // namespace

/// Follows one clock.
int followClock(const QByteArray &clock)
{
    const bool second = clock == "second";
    waybar::StatusOutput output([second] { return state(second); });
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &output, &waybar::StatusOutput::update);
    timer.start(kPollMs);
    output.start();
    return QCoreApplication::exec();
}

}  // namespace clk
