#include "modules/audio/level_meter.h"

#include <PulseAudioQt/Context>

#include <QPainter>

#include <pulse/pulseaudio.h>

#include <algorithm>

namespace mixer {
namespace {

/// Peaks per second.
constexpr int kRate = 25;

}  // namespace

/// Creates an inactive meter.
LevelMeter::LevelMeter(const QString &source, const ui::Roles &roles, QWidget *parent)
    : QWidget(parent), m_source(source), m_roles(roles)
{
    setFixedHeight(6);
}

/// Stops recording.
LevelMeter::~LevelMeter()
{
    setActive(false);
}

/// Opens or closes a peak-detecting record stream on the shared connection.
void LevelMeter::setActive(bool active)
{
    if (!active) {
        if (!m_stream)
            return;
        pa_stream_set_read_callback(m_stream, nullptr, nullptr);
        pa_stream_disconnect(m_stream);
        pa_stream_unref(m_stream);
        m_stream = nullptr;
        m_peak = 0;
        update();
        return;
    }
    pa_context *context = PulseAudioQt::Context::instance()->context();
    if (m_stream || !context || pa_context_get_state(context) != PA_CONTEXT_READY)
        return;
    const pa_sample_spec spec{PA_SAMPLE_FLOAT32NE, kRate, 1};
    m_stream = pa_stream_new(context, "Peak detect", &spec, nullptr);
    if (!m_stream)
        return;
    pa_buffer_attr attributes{};
    attributes.maxlength = static_cast<uint32_t>(-1);
    attributes.fragsize = sizeof(float);
    pa_stream_set_read_callback(m_stream, &LevelMeter::read, this);
    // The stream must stay on its own input when the default input changes.
    const auto flags = static_cast<pa_stream_flags_t>(PA_STREAM_DONT_MOVE | PA_STREAM_PEAK_DETECT
                                                      | PA_STREAM_ADJUST_LATENCY);
    if (pa_stream_connect_record(m_stream, m_source.toUtf8().constData(), &attributes, flags) < 0) {
        pa_stream_unref(m_stream);
        m_stream = nullptr;
    }
}

/// Keeps the last sample of the available data, which is the newest peak.
void LevelMeter::read(pa_stream *stream, size_t, void *meter)
{
    auto *self = static_cast<LevelMeter *>(meter);
    const void *data = nullptr;
    size_t bytes = 0;
    if (pa_stream_peek(stream, &data, &bytes) < 0 || bytes == 0)
        return;
    // A hole in the stream has a size but no data.
    if (data && bytes >= sizeof(float)) {
        const float value = static_cast<const float *>(data)[bytes / sizeof(float) - 1];
        self->m_peak = std::clamp(value, 0.0F, 1.0F);
        self->update();
    }
    pa_stream_drop(stream);
}

/// Draws the track and the current peak.
void LevelMeter::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_roles.raised);
    painter.drawRoundedRect(rect(), 3, 3);
    if (m_peak > 0.001F) {
        painter.setBrush(m_roles.primary);
        painter.drawRoundedRect(QRectF(0, 0, std::max(width() * static_cast<double>(m_peak), 6.0), height()), 3, 3);
    }
}

}  // namespace mixer
