#pragma once

#include "core/popup_page.h"
#include "core/theme.h"
#include "modules/time/preferences.h"

#include <QDate>
#include <QTimer>

class QLabel;
class QToolButton;
class QVBoxLayout;

namespace clk {

class CalendarGrid;

/// The clock popup: the time, the other time zones, a month calendar and its holidays.
class Page : public popup::Page {
    Q_OBJECT

public:
    /// Builds the cards from the preferences and starts the clock.
    Page(const ui::Roles &roles, QWidget *parent = nullptr);

protected:
    /// Page Up and Page Down step months, Home returns to today.
    void keyPressEvent(QKeyEvent *event) override;

private:
    /// A zone listed under the clock.
    struct Row {
        QByteArray id;
        QLabel *time = nullptr;
        QLabel *difference = nullptr;
    };

    /// Updates the clock and the zones, and the calendar when the day changes.
    void refresh();
    /// Shows the month that many months away from the shown one.
    void step(int months);
    /// Fills the grid and the list of holidays for the shown month.
    void showMonth();

    ui::Roles m_roles;
    Preferences m_preferences;
    QLabel *m_time;
    QLabel *m_date;
    QList<Row> m_rows;
    QLabel *m_title;
    QToolButton *m_todayButton;
    CalendarGrid *m_grid;
    QVBoxLayout *m_holidayList;
    QDate m_today;
    /// First day of the shown month.
    QDate m_month;
    QTimer m_timer;
};

}  // namespace clk
