#include "modules/audio/glyphs.h"
#include "modules/audio/volume_widgets.h"
#include "modules/audio/sound_view.h"

#include "modules/audio/feedback.h"
#include "modules/audio/apps_section.h"
#include "modules/audio/preferences.h"
#include "core/icons.h"

#include <PulseAudioQt/Device>

#include <QAbstractItemView>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QProcess>
#include <QStandardItemModel>
#include <QToolButton>
#include <QVBoxLayout>

namespace popup {

/// Builds the page and keeps it in step with the sound server.
SoundView::SoundView(audio::AudioService &audio, const ui::Roles &roles, QWidget *parent)
    : Page(parent), m_audio(audio), m_roles(roles)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(ui::rem(0.6));

    auto *header = new QHBoxLayout;
    auto *title = new QLabel(tr("Sound"), this);
    title->setProperty("textRole", "section");
    header->addWidget(title, 1);
    const auto headerButton = [this, header](const QString &glyph, const QString &name) {
        auto *button = new QToolButton(this);
        button->setIcon(ui::glyphIcon(glyph, m_roles.onSurfaceVariant, ui::rem(1.25)));
        button->setToolTip(name);
        button->setAccessibleName(name);
        button->setFocusPolicy(Qt::TabFocus);
        header->addWidget(button);
        return button;
    };
    connect(headerButton(QStringLiteral("Settings"), tr("Popup settings")), &QToolButton::clicked,
            this, &SoundView::settingsRequested);
    connect(headerButton(QStringLiteral("Close"), tr("Close")), &QToolButton::clicked, this, &SoundView::closeRequested);
    layout->addLayout(header);

    layout->addWidget(createChannel(m_output, tr("Output")));
    layout->addWidget(createChannel(m_input, tr("Microphone")));
    m_apps = new AppsSection(audio, roles, this);
    layout->addWidget(m_apps);

    auto *system = new QPushButton(tr("Sound settings"), this);
    system->setFocusPolicy(Qt::TabFocus);
    layout->addWidget(system);
    connect(system, &QPushButton::clicked, this, [this] {
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {QStringLiteral("audio"), QStringLiteral("mixer")});
        emit closeRequested();
    });

    connect(&audio, &audio::AudioService::changed, this, [this] {
        refresh(m_output);
        refresh(m_input);
        m_apps->refresh();
    });
    refresh(m_output);
    refresh(m_input);
}

/// Builds one direction's section and connects its controls.
QWidget *SoundView::createChannel(Channel &channel, const QString &title)
{
    auto *section = new ui::FieldGroup(m_roles, title, this);
    auto *layout = new QVBoxLayout(section);
    layout->setContentsMargins(0, 0, 0, 0);

    auto *level = new QHBoxLayout;
    channel.mute = new ui::MuteButton(m_roles, section);
    level->addWidget(channel.mute);
    channel.slider = new ui::VolumeSlider(section);
    channel.slider->setAccessibleName(channel.direction == audio::Direction::Output ? tr("Output volume")
                                                                                   : tr("Microphone sensitivity"));
    channel.percent = new QLabel(section);
    channel.percent->setMinimumWidth(ui::rem(2.8));
    channel.percent->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    level->addWidget(channel.slider, 1);
    level->addWidget(channel.percent);
    layout->addLayout(level);

    channel.devices = new ui::Dropdown(m_roles, section);
    channel.devices->setAccessibleName(channel.direction == audio::Direction::Output ? tr("Output device")
                                                                                    : tr("Input device"));
    layout->addWidget(channel.devices);

    const audio::Direction direction = channel.direction;
    connect(channel.slider, &QSlider::valueChanged, this, [this, direction](int value) {
        if (auto *device = m_audio.defaultDevice(direction))
            audio::AudioService::apply(device, audio::setPercent(value));
    });
    connect(channel.mute, &QToolButton::clicked, this, [this, direction] {
        if (auto *device = m_audio.defaultDevice(direction))
            audio::AudioService::apply(device, audio::toggleMute(audio::AudioService::level(device)));
    });
    if (direction == audio::Direction::Output) {
        ui::VolumeSlider *slider = channel.slider;
        connect(slider, &ui::VolumeSlider::settled, this, [this, slider] {
            const auto *device = m_audio.defaultDevice(audio::Direction::Output);
            if (device && !device->isMuted() && slider->value() > 0 && audio::loadPreferences().feedback)
                audio::playVolumeFeedback(device->name());
        });
    }
    ui::Dropdown *devices = channel.devices;
    connect(devices, &QComboBox::activated, this, [this, direction, devices](int index) {
        // The list is read again because the objects shown may be gone by now. Items are matched by
        // device and port, since two devices may carry the same description.
        const QPoint chosen = devices->itemData(index).toPoint();
        const auto choices = m_audio.choices(direction);
        for (const audio::Choice &choice : choices) {
            if (QPoint(static_cast<int>(choice.device->index()), choice.port) == chosen) {
                m_audio.select(direction, choice);
                break;
            }
        }
    });
    return section;
}

/// Brings one section up to date with the default device and the device list.
void SoundView::refresh(Channel &channel)
{
    auto *device = m_audio.defaultDevice(channel.direction);
    const audio::Level level = device ? audio::AudioService::level(device) : audio::Level{0, true};
    const bool output = channel.direction == audio::Direction::Output;
    QString action;
    if (output)
        action = level.muted ? tr("Turn sound on") : tr("Turn sound off");
    else
        action = level.muted ? tr("Turn microphone on") : tr("Turn microphone off");
    channel.mute->setEnabled(device);
    channel.mute->showState(output ? audio::speakerGlyph(level) : audio::microphoneGlyph(level), level.muted, action);
    channel.slider->setEnabled(device);
    channel.slider->showValue(level.percent);
    channel.slider->showMuted(level.muted);
    channel.percent->setText(tr("%1%").arg(level.percent));

    // Rebuilding an open list would close it under the pointer.
    if (channel.devices->view()->isVisible())
        return;
    const auto choices = m_audio.choices(channel.direction);
    const QSignalBlocker blocker(channel.devices);
    channel.devices->clear();
    int current = -1;
    for (int i = 0; i < choices.size(); ++i) {
        const audio::Choice &choice = choices[i];
        channel.devices->addItem(choice.label, QPoint(static_cast<int>(choice.device->index()), choice.port));
        channel.devices->setItemData(i, choice.label.toHtmlEscaped(), Qt::ToolTipRole);
        // An unplugged port cannot become the output or input, so it is listed but not selectable.
        if (!choice.available) {
            if (auto *model = qobject_cast<QStandardItemModel *>(channel.devices->model()))
                model->item(i)->setEnabled(false);
        }
        if (choices[i].current)
            current = i;
    }
    channel.devices->setCurrentIndex(current);
    // The shown name may be cut off.
    channel.devices->setToolTip(channel.devices->currentText().toHtmlEscaped());
    channel.devices->setEnabled(!choices.isEmpty());
}

}  // namespace popup
