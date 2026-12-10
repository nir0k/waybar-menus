#include "modules/audio/glyphs.h"
#include "modules/audio/osd_window.h"

#include "core/icons.h"

#include <LayerShellQt/Window>

#include <PulseAudioQt/Device>

#include <QPainter>
#include <QWindow>

namespace osd {
namespace {

/// Distance from the screen edges.
constexpr int kGap = 8;
/// Distance from a bar at the top: enough to clear the bar's tooltip, which the compositor
/// draws above every layer surface and which is open while the pointer scrolls over the bar.
constexpr int kTopGap = 60;

}  // namespace

/// Creates the surface at the popup's configured place on the active output.
OsdWindow::OsdWindow(audio::AudioService &audio) : m_audio(audio), m_roles(ui::roles(settings::load()))
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput);
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setFixedSize(ui::rem(19), ui::rem(4.4));

    winId();
    auto *shell = LayerShellQt::Window::get(windowHandle());
    shell->setScope(QStringLiteral("waybar-menus-audio-osd"));
    shell->setLayer(LayerShellQt::Window::LayerOverlay);
    shell->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityNone);
    shell->setActivateOnShow(false);
    shell->setWantsToBeOnActiveScreen(true);
    // An exclusive zone of zero keeps the surface clear of bars without reserving room.
    shell->setExclusiveZone(0);

    const auto position = settings::load().position;
    const bool bottom = position == settings::Position::BottomLeft || position == settings::Position::BottomRight;
    LayerShellQt::Window::Anchors anchors = bottom ? LayerShellQt::Window::AnchorBottom : LayerShellQt::Window::AnchorTop;
    if (position == settings::Position::TopLeft || position == settings::Position::BottomLeft)
        anchors |= LayerShellQt::Window::AnchorLeft;
    else if (position != settings::Position::TopCenter)
        anchors |= LayerShellQt::Window::AnchorRight;
    shell->setAnchors(anchors);
    shell->setMargins({kGap, kTopGap, kGap, kGap});

    connect(&audio, &audio::AudioService::changed, this, qOverload<>(&QWidget::update));
}

/// Shows the default device of the direction and follows its changes.
void OsdWindow::showDirection(audio::Direction direction)
{
    m_direction = direction;
    update();
}

/// Draws the card with the current level.
void OsdWindow::paintEvent(QPaintEvent *)
{
    const bool output = m_direction == audio::Direction::Output;
    const auto *device = m_audio.defaultDevice(m_direction);
    const audio::Level level = device ? audio::AudioService::level(device) : audio::Level{0, true};

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(m_roles.outline, 1));
    painter.setBrush(m_roles.background);
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 12, 12);

    const int icon = ui::rem(1.9);
    const int padding = ui::rem();
    painter.drawImage(QRect(padding, (height() - icon) / 2, icon, icon),
                      ui::glyphImage(output ? audio::speakerGlyph(level) : audio::microphoneGlyph(level),
                                     level.muted ? m_roles.onSurfaceVariant : m_roles.primary,
                                     qRound(icon * devicePixelRatioF() * 2)));

    QString caption;
    if (output)
        caption = level.muted ? tr("Sound off") : tr("Sound");
    else
        caption = level.muted ? tr("Microphone off") : tr("Microphone");

    const int left = padding * 2 + icon;
    const int right = width() - padding;
    QFont font = painter.font();
    font.setPixelSize(ui::rem(0.92));
    painter.setFont(font);
    painter.setPen(m_roles.onSurfaceVariant);
    const QRect line(left, ui::rem(0.65), right - left, ui::rem(1.5));
    painter.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, caption);
    painter.setPen(m_roles.onSurface);
    painter.drawText(line, Qt::AlignRight | Qt::AlignVCenter, tr("%1%").arg(level.percent));

    const QRectF track(left, ui::rem(2.7), right - left, 6);
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_roles.raised);
    painter.drawRoundedRect(track, 3, 3);
    const double share = std::min(level.percent, audio::kMaxPercent) / static_cast<double>(audio::kMaxPercent);
    if (share > 0) {
        painter.setBrush(level.muted ? m_roles.outline : m_roles.primary);
        painter.drawRoundedRect(QRectF(track.topLeft(), QSizeF(std::max(track.width() * share, 6.0), 6)), 3, 3);
    }
}

}  // namespace osd
