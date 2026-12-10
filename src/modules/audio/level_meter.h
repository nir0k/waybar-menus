#pragma once

#include "core/theme.h"

#include <QWidget>

struct pa_stream;

namespace mixer {

/// A bar that shows the live peak level of one input. It records from the input only while
/// active.
class LevelMeter : public QWidget {
    Q_OBJECT

public:
    /// Creates an inactive meter of the source with the sound server name.
    LevelMeter(const QString &source, const ui::Roles &roles, QWidget *parent = nullptr);
    /// Stops recording.
    ~LevelMeter() override;
    /// Starts or stops recording; repeating the same state does nothing.
    void setActive(bool active);

protected:
    /// Draws the track and the current peak.
    void paintEvent(QPaintEvent *event) override;

private:
    /// Takes the newest peak from the stream.
    static void read(pa_stream *stream, size_t bytes, void *meter);

    QString m_source;
    ui::Roles m_roles;
    pa_stream *m_stream = nullptr;
    float m_peak = 0;
};

}  // namespace mixer
