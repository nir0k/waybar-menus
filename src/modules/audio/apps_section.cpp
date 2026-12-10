#include "modules/audio/glyphs.h"
#include "modules/audio/volume_widgets.h"
#include "modules/audio/apps_section.h"

#include "core/icons.h"

#include <PulseAudioQt/Client>

#include <QHBoxLayout>
#include <QSet>

using PulseAudioQt::SinkInput;

namespace popup {
namespace {

/// Returns the name of the application behind a stream.
QString applicationName(const SinkInput *stream)
{
    const QString property = stream->properties().value(QStringLiteral("application.name")).toString();
    if (!property.isEmpty())
        return property;
    return stream->client() ? stream->client()->name() : stream->name();
}

}  // namespace

/// Creates the section.
AppsSection::AppsSection(audio::AudioService &audio, const ui::Roles &roles, QWidget *parent, bool foldable)
    : QWidget(parent), m_audio(audio), m_roles(roles), m_foldable(foldable)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    m_header = new QPushButton(this);
    m_header->setObjectName(QStringLiteral("disclosure"));
    m_header->setFocusPolicy(Qt::TabFocus);
    auto *top = new QHBoxLayout;
    if (foldable) {
        auto *icon = new QToolButton(this);
        QIcon glyph = ui::glyphIcon(QStringLiteral("Reset"), roles.onSurfaceVariant, ui::rem());
        // The generated disabled variant of a grey glyph is barely different, so it is drawn faint.
        glyph.addPixmap(ui::glyphIcon(QStringLiteral("Reset"), roles.outline, ui::rem()).pixmap(QSize(ui::rem(), ui::rem()), 2.0),
                        QIcon::Disabled);
        icon->setIcon(glyph);
        m_reset = icon;
        top->addWidget(m_header, 1);
        const QString hint = tr("Reset all application volumes to 100% and unmute");
        m_reset->setToolTip(hint);
        m_reset->setAccessibleName(hint);
        m_reset->setFocusPolicy(Qt::TabFocus);
        top->addWidget(m_reset);
        connect(m_reset, &QAbstractButton::clicked, this, [this] { m_audio.resetApplications(); });
    }
    layout->addLayout(top);

    auto *content = new QWidget;
    m_list = new QVBoxLayout(content);
    m_list->setContentsMargins(foldable ? 4 : 0, 0, foldable ? 4 : 0, 0);
    m_empty = new QLabel(foldable ? tr("Nothing is playing")
                                  : tr("Nothing is playing. Applications appear here while they play sound."),
                         content);
    m_empty->setWordWrap(true);
    m_empty->setProperty("textRole", "muted");
    m_list->addWidget(m_empty);

    m_scroll = new QScrollArea(this);
    m_scroll->setFocusPolicy(Qt::NoFocus);
    m_scroll->setWidget(content);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    layout->addWidget(m_scroll);

    connect(m_header, &QPushButton::clicked, this, [this] { setExpanded(!m_expanded); });
    m_header->setVisible(foldable);
    setExpanded(!foldable);
}

/// Shows or hides the list and redraws the chevron.
void AppsSection::setExpanded(bool expanded)
{
    m_expanded = expanded;
    m_scroll->setVisible(expanded);
    m_header->setIcon(ui::glyphIcon(expanded ? QStringLiteral("ChevronDown") : QStringLiteral("ChevronRight"),
                                    m_roles.onSurfaceVariant, ui::rem()));
    refresh();
}

/// Builds the row of a stream and connects its controls to it.
AppsSection::Row AppsSection::createRow(SinkInput *stream)
{
    Row row;
    row.widget = new QWidget;
    auto *layout = new QVBoxLayout(row.widget);
    layout->setContentsMargins(0, 0, 0, 4);
    layout->setSpacing(2);
    row.name = new ui::ElidedLabel(row.widget);
    layout->addWidget(row.name);

    auto *line = new QHBoxLayout;
    row.mute = new ui::MuteButton(m_roles, row.widget);
    row.slider = new ui::VolumeSlider(row.widget);
    row.percent = new QLabel(row.widget);
    if (m_foldable)
        row.percent->setProperty("textRole", "muted");
    row.percent->setMinimumWidth(ui::rem(3.6));
    row.percent->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    line->addWidget(row.mute);
    line->addWidget(row.slider, 1);
    line->addWidget(row.percent);
    layout->addLayout(line);

    const QPointer<SinkInput> target(stream);
    connect(row.slider, &QSlider::valueChanged, this, [target](int value) {
        if (target)
            audio::AudioService::apply(target, audio::setPercent(value));
    });
    connect(row.mute, &QToolButton::clicked, this, [target] {
        if (target)
            audio::AudioService::apply(target, audio::toggleMute(audio::AudioService::level(target)));
    });
    return row;
}

/// Brings the rows up to date with the playback streams.
void AppsSection::refresh()
{
    const QList<SinkInput *> streams = m_audio.applications();
    m_header->setText(tr("Applications (%1)").arg(streams.size()));

    QSet<quint32> playing;
    for (const SinkInput *stream : streams)
        playing.insert(stream->index());
    for (auto it = m_rows.begin(); it != m_rows.end();) {
        if (playing.contains(it.key())) {
            ++it;
            continue;
        }
        delete it->widget;
        it = m_rows.erase(it);
    }
    for (SinkInput *stream : streams) {
        if (!m_rows.contains(stream->index())) {
            const Row row = createRow(stream);
            m_list->addWidget(row.widget);
            m_rows.insert(stream->index(), row);
        }
        const Row &row = m_rows[stream->index()];
        const audio::Level level = audio::AudioService::level(stream);
        row.name->setFullText(applicationName(stream));
        row.slider->showValue(level.percent);
        row.slider->setAccessibleName(tr("Volume of %1").arg(applicationName(stream)));
        row.slider->showMuted(level.muted);
        row.percent->setText(level.muted ? tr("Muted") : tr("%1%").arg(level.percent));
        const QString name = applicationName(stream);
        row.mute->showState(audio::speakerGlyph(level), level.muted,
                            level.muted ? tr("Unmute %1").arg(name) : tr("Mute %1").arg(name));
    }
    m_empty->setVisible(streams.isEmpty());
    if (m_reset)
        m_reset->setEnabled(m_audio.canResetApplications());

    m_list->activate();
    const int wanted = m_list->sizeHint().height() + 2;
    m_scroll->setFixedHeight(m_foldable ? std::min(wanted, ui::rem(14)) : wanted);
}

}  // namespace popup
