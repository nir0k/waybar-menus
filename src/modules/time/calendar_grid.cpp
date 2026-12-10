#include "modules/time/calendar_grid.h"

#include "modules/time/calendar.h"

#include <QHelpEvent>
#include <QLocale>
#include <QPainter>
#include <QToolTip>
#include <QWheelEvent>

#include <algorithm>

namespace clk {

/// Creates the grid.
CalendarGrid::CalendarGrid(const ui::Roles &roles, QWidget *parent) : QWidget(parent), m_roles(roles) {}

/// Keeps what to draw.
void CalendarGrid::setMonth(const QDate &month, const QDate &today, Qt::DayOfWeek firstDay, bool weekNumbers,
                            const QMap<QDate, QList<Holiday>> &holidays)
{
    m_month = month;
    m_today = today;
    m_firstDay = firstDay;
    m_weekNumbers = weekNumbers;
    m_holidays = holidays;
    setAccessibleName(QLocale().standaloneMonthName(month.month()) + QLatin1Char(' ') + QString::number(month.year()));
    update();
}

/// Gives every cell the same height.
QSize CalendarGrid::sizeHint() const
{
    return {ui::rem(18), ui::rem(2) * 7};
}

/// Splits the width into the optional week column and seven days.
QRectF CalendarGrid::cell(int column, int row) const
{
    const qreal weeks = m_weekNumbers ? ui::rem(2) : 0;
    const qreal width = (this->width() - weeks) / 7;
    const qreal height = this->height() / 7.0;
    return {weeks + column * width, row * height, width, height};
}

/// Draws the month.
void CalendarGrid::paintEvent(QPaintEvent *)
{
    if (!m_month.isValid())
        return;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QColor red(m_roles.dark ? 0xfb4934 : 0x9d0006);
    QColor faint = m_roles.onSurfaceVariant;
    faint.setAlphaF(0.45);

    QFont small = font();
    small.setPixelSize(ui::rem(0.85));
    const QList<QDate> days = monthGrid(m_month, m_firstDay);

    painter.setFont(small);
    for (int column = 0; column < 7; ++column) {
        const int day = days[column].dayOfWeek();
        painter.setPen(day >= Qt::Saturday ? red : m_roles.onSurfaceVariant);
        painter.drawText(cell(column, 0), Qt::AlignCenter, QLocale().standaloneDayName(day, QLocale::ShortFormat));
    }
    if (m_weekNumbers) {
        painter.setPen(faint);
        for (int row = 0; row < 6; ++row) {
            const QRectF first = cell(0, row + 1);
            painter.drawText(QRectF(0, first.top(), first.left(), first.height()), Qt::AlignCenter,
                             QString::number(rowWeekNumber(days[row * 7])));
        }
    }

    painter.setFont(font());
    for (int i = 0; i < days.size(); ++i) {
        const QDate day = days[i];
        const QRectF rect = cell(i % 7, i / 7 + 1);
        const QList<Holiday> holidays = m_holidays.value(day);
        const bool inside = day.month() == m_month.month();
        const bool today = day == m_today;
        const bool off = day.dayOfWeek() >= Qt::Saturday
                         || std::any_of(holidays.cbegin(), holidays.cend(), [](const Holiday &h) { return h.dayOff; });

        QColor text = off ? red : m_roles.onSurface;
        if (!inside)
            text.setAlphaF(0.4);
        if (today) {
            const qreal side = std::min(rect.width(), rect.height()) - 2;
            QRectF mark(0, 0, side, side);
            mark.moveCenter(rect.center());
            painter.setPen(Qt::NoPen);
            painter.setBrush(m_roles.primary);
            painter.drawRoundedRect(mark, 8, 8);
            text = m_roles.onPrimary;
        }
        painter.setPen(text);
        painter.drawText(rect, Qt::AlignCenter, QString::number(day.day()));
        if (!holidays.isEmpty()) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(text);
            painter.drawEllipse(QPointF(rect.center().x(), rect.bottom() - ui::rem(0.3)), 2, 2);
        }
    }
}

/// One notch is one month; touchpads add up to it.
void CalendarGrid::wheelEvent(QWheelEvent *event)
{
    m_wheel += event->angleDelta().y();
    const int steps = m_wheel / 120;
    if (steps != 0) {
        m_wheel -= steps * 120;
        emit stepRequested(-steps);
    }
    event->accept();
}

/// Shows the names as a tooltip.
bool CalendarGrid::event(QEvent *event)
{
    if (event->type() != QEvent::ToolTip || !m_month.isValid())
        return QWidget::event(event);
    const auto *help = static_cast<QHelpEvent *>(event);
    const QList<QDate> days = monthGrid(m_month, m_firstDay);
    for (int i = 0; i < days.size(); ++i) {
        if (!cell(i % 7, i / 7 + 1).contains(help->pos()))
            continue;
        QStringList names;
        for (const Holiday &holiday : m_holidays.value(days[i]))
            names.append(QStringLiteral("%1 · %2").arg(holiday.name, holiday.country));
        if (!names.isEmpty()) {
            QToolTip::showText(help->globalPos(), names.join(QLatin1Char('\n')), this);
            return true;
        }
    }
    QToolTip::hideText();
    return true;
}

}  // namespace clk
