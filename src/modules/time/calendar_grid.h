#pragma once

#include "core/theme.h"
#include "modules/time/holidays.h"

#include <QWidget>

namespace clk {

/// The days of one month: weekends and days off in red, a dot under holidays, today filled.
class CalendarGrid : public QWidget {
    Q_OBJECT

public:
    /// Creates an empty grid.
    CalendarGrid(const ui::Roles &roles, QWidget *parent = nullptr);
    /// Shows the month with the given holidays.
    void setMonth(const QDate &month, const QDate &today, Qt::DayOfWeek firstDay, bool weekNumbers,
                  const QMap<QDate, QList<Holiday>> &holidays);
    /// Returns the size of seven columns and the day names above six rows.
    QSize sizeHint() const override;

signals:
    /// The wheel asked for a month earlier or later.
    void stepRequested(int months);

protected:
    /// Draws the day names, the week numbers and the days.
    void paintEvent(QPaintEvent *event) override;
    /// Turns the wheel into month steps.
    void wheelEvent(QWheelEvent *event) override;
    /// Names the holidays of the day under the pointer.
    bool event(QEvent *event) override;

private:
    /// Returns the rectangle of a column and a row; row 0 holds the day names.
    QRectF cell(int column, int row) const;

    ui::Roles m_roles;
    QDate m_month;
    QDate m_today;
    Qt::DayOfWeek m_firstDay = Qt::Monday;
    bool m_weekNumbers = false;
    QMap<QDate, QList<Holiday>> m_holidays;
    int m_wheel = 0;
};

}  // namespace clk
