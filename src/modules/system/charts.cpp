#include "modules/system/charts.h"

#include <QPainter>
#include <QPainterPath>

#include <algorithm>

namespace sys {

/// Creates an empty chart.
HistoryChart::HistoryChart(const ui::Roles &roles, QWidget *parent) : QWidget(parent), m_roles(roles)
{
    setFixedHeight(ui::rem(3.6));
}

/// Stores the top value.
void HistoryChart::setScale(int maximum)
{
    m_maximum = maximum;
}

/// Stores the levels.
void HistoryChart::setThresholds(const Threshold &warning, const Threshold &critical)
{
    m_thresholds = {warning, critical};
    update();
}

/// Stores the values.
void HistoryChart::setValues(const QList<qint64> &times, const QList<double> &values)
{
    m_times = times;
    m_values = values;
    update();
}

/// Draws the newest sample at the right edge.
void HistoryChart::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF frame = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    painter.setPen(QPen(m_roles.outlineVariant, 1));
    painter.drawRoundedRect(frame, 4, 4);

    const QRectF area = frame.adjusted(2, 3, -2, -3);
    const auto height = [&](double value) {
        return area.bottom() - area.height() * std::clamp(value / m_maximum, 0.0, 1.0);
    };
    for (const Threshold &threshold : std::as_const(m_thresholds)) {
        painter.setPen(QPen(threshold.color, 1, Qt::DashLine));
        const double y = height(threshold.value);
        painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
    }
    if (m_times.isEmpty())
        return;
    const qint64 end = m_times.constLast();
    QPainterPath path;
    // A path that holds only a starting point still reports itself as empty.
    bool started = false;
    for (qsizetype i = 0; i < std::min(m_values.size(), m_times.size()); ++i) {
        const double x = area.right() - area.width() * (end - m_times[i]) / (kHistory * kIntervalMs);
        const double y = height(m_values[i]);
        if (x < area.left())
            continue;
        // A negative value is a reading that failed.
        if (m_values[i] < 0) {
            started = false;
            continue;
        }
        if (!started || m_times[i] - m_times[i - 1] > 3 * kIntervalMs)
            path.moveTo(x, y);
        else
            path.lineTo(x, y);
        started = true;
    }
    painter.setPen(QPen(m_roles.primary, 1.6));
    painter.drawPath(path);
}

/// Creates an empty row of bars.
ThreadBars::ThreadBars(const ui::Roles &roles, QWidget *parent) : QWidget(parent), m_roles(roles)
{
    setFixedHeight(ui::rem(2.2));
}

/// Stores the loads.
void ThreadBars::setValues(const QList<int> &loads)
{
    m_loads = loads;
    QStringList text;
    for (const int load : loads)
        text.append(QStringLiteral("%1%").arg(load));
    setToolTip(text.join(QStringLiteral(", ")));
    setAccessibleDescription(toolTip());
    update();
}

/// Draws the bars side by side.
void ThreadBars::paintEvent(QPaintEvent *)
{
    if (m_loads.isEmpty())
        return;
    QPainter painter(this);
    const double gap = 2;
    const double bar = (width() - gap * (m_loads.size() - 1)) / m_loads.size();
    for (qsizetype i = 0; i < m_loads.size(); ++i) {
        const QRectF slot(i * (bar + gap), 0, bar, height());
        painter.fillRect(slot, m_roles.outlineVariant);
        const double filled = height() * m_loads[i] / 100.0;
        painter.fillRect(QRectF(slot.left(), height() - filled, bar, filled), m_roles.primary);
    }
}

/// Creates an empty bar.
UsageBar::UsageBar(const ui::Roles &roles, QWidget *parent) : QWidget(parent), m_roles(roles), m_color(roles.primary)
{
    setFixedHeight(ui::rem(0.4));
}

/// Stores the share.
void UsageBar::setValues(int percent, const QColor &color)
{
    m_percent = std::clamp(percent, 0, 100);
    m_color = color;
    update();
}

/// Draws the track and the filled part.
void UsageBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    const double radius = height() / 2.0;
    painter.setBrush(m_roles.outlineVariant);
    painter.drawRoundedRect(rect(), radius, radius);
    painter.setBrush(m_color);
    painter.drawRoundedRect(QRectF(0, 0, width() * m_percent / 100.0, height()), radius, radius);
}

}  // namespace sys
