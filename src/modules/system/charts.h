#pragma once

#include "core/theme.h"
#include "modules/system/sampler.h"

#include <QList>
#include <QWidget>

namespace sys {

/// A level the values are judged against, drawn across the chart.
struct Threshold {
    int value = 0;
    QColor color;
};

/// The values of the last five minutes as a line.
class HistoryChart : public QWidget {
    Q_OBJECT

public:
    /// Creates an empty chart.
    HistoryChart(const ui::Roles &roles, QWidget *parent = nullptr);
    /// Sets the value at the top of the chart; percentages need 100.
    void setScale(int maximum);
    /// Draws a dashed line at each level.
    void setThresholds(const Threshold &warning, const Threshold &critical);
    /// Shows the values at the sample times.
    void setValues(const QList<qint64> &times, const QList<double> &values);

protected:
    /// Draws the frame and the line; a pause in sampling leaves a gap.
    void paintEvent(QPaintEvent *event) override;

private:
    ui::Roles m_roles;
    QList<qint64> m_times;
    QList<double> m_values;
    QList<Threshold> m_thresholds;
    int m_maximum = 100;
};

/// One upright bar per processor.
class ThreadBars : public QWidget {
    Q_OBJECT

public:
    /// Creates an empty row of bars.
    ThreadBars(const ui::Roles &roles, QWidget *parent = nullptr);
    /// Shows the loads in percent.
    void setValues(const QList<int> &loads);

protected:
    /// Draws the bars.
    void paintEvent(QPaintEvent *event) override;

private:
    ui::Roles m_roles;
    QList<int> m_loads;
};

/// A horizontal bar showing how full something is.
class UsageBar : public QWidget {
    Q_OBJECT

public:
    /// Creates an empty bar.
    UsageBar(const ui::Roles &roles, QWidget *parent = nullptr);
    /// Shows the share in percent in the colour of its severity.
    void setValues(int percent, const QColor &color);

protected:
    /// Draws the bar.
    void paintEvent(QPaintEvent *event) override;

private:
    ui::Roles m_roles;
    QColor m_color;
    int m_percent = 0;
};

}  // namespace sys
