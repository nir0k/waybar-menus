#include "modules/audio/glyphs.h"
#include "modules/audio/volume_widgets.h"
#include "modules/audio/mixer_window.h"

#include "modules/audio/feedback.h"
#include "modules/audio/level_meter.h"
#include "modules/audio/apps_section.h"
#include "core/settings.h"
#include "modules/audio/preferences.h"
#include "core/icons.h"

#include <PulseAudioQt/Card>
#include <PulseAudioQt/Context>
#include <PulseAudioQt/Port>
#include <PulseAudioQt/Profile>
#include <PulseAudioQt/Sink>
#include <PulseAudioQt/Source>

#include <QAbstractItemView>
#include <QApplication>
#include <QFileSystemWatcher>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QScrollBar>
#include <QSet>
#include <QShortcut>
#include <QStackedWidget>
#include <QStandardItemModel>
#include <QTabBar>
#include <QTimer>
#include <QVBoxLayout>
#include <QWindow>

#include <algorithm>

using PulseAudioQt::Card;
using PulseAudioQt::Context;
using PulseAudioQt::Device;
using PulseAudioQt::Profile;

namespace mixer {
namespace {

/// Index that no device or card has.
constexpr quint32 kNone = 0xffffffff;
/// Order of the tabs.
enum Tab { OutputTab, InputTab, ApplicationsTab };

/// Reports whether nothing is plugged into any port of a device that has ports.
bool unplugged(const Device *device)
{
    const auto ports = device->ports();
    return !ports.isEmpty() && std::all_of(ports.begin(), ports.end(), [](const auto *port) {
        return port->availability() == Profile::Unavailable;
    });
}

/// Returns the devices of a direction without the monitors of outputs, grouped by card so that
/// a device keeps its place when a profile change creates it anew. Unplugged ones come last.
QList<Device *> devices(audio::Direction direction)
{
    QList<Device *> result;
    if (direction == audio::Direction::Output) {
        for (auto *sink : Context::instance()->sinks())
            result.append(sink);
    } else {
        for (auto *source : Context::instance()->sources()) {
            if (!source->name().endsWith(QLatin1String(".monitor")))
                result.append(source);
        }
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const Device *a, const Device *b) { return a->cardIndex() < b->cardIndex(); });
    std::stable_partition(result.begin(), result.end(), [](const Device *device) { return !unplugged(device); });
    return result;
}

/// Returns the live device with the index, or nullptr once it is gone.
Device *findDevice(audio::Direction direction, quint32 index)
{
    for (Device *device : devices(direction)) {
        if (device->index() == index)
            return device;
    }
    return nullptr;
}

/// Returns the live card with the index, or nullptr once it is gone.
Card *findCard(quint32 index)
{
    for (Card *card : Context::instance()->cards()) {
        if (card->index() == index)
            return card;
    }
    return nullptr;
}

/// Reports whether recording from the input would only serve to switch a headset to its
/// low-quality mode: the stand-in input of a headset that is not in headset mode.
bool idleHeadsetInput(const Device *device)
{
    if (device->properties().value(QStringLiteral("bluez5.loopback")).toString() != QLatin1String("true"))
        return false;
    // "bluez_input.AA:BB:..." belongs to the card "bluez_card.AA_BB_...".
    const QString address = device->name().section(QLatin1Char('.'), 1).replace(QLatin1Char(':'), QLatin1Char('_'));
    for (const Card *card : Context::instance()->cards()) {
        if (card->name() != QLatin1String("bluez_card.") + address)
            continue;
        const auto profiles = card->profiles();
        const auto active = static_cast<qsizetype>(card->activeProfileIndex());
        return active >= profiles.size() || !profiles[active]->name().startsWith(QLatin1String("headset"));
    }
    return true;
}

/// Returns the name a card is shown with when it has no device.
QString cardName(const Card *card)
{
    const QString description = card->properties().value(QStringLiteral("device.description")).toString();
    return description.isEmpty() ? card->name() : description;
}

/// Disables one item of a drop-down.
void disableItem(QComboBox *box, int index)
{
    if (auto *model = qobject_cast<QStandardItemModel *>(box->model()))
        model->item(index)->setEnabled(false);
}

/// Creates a framed block.
QFrame *block(QWidget *parent)
{
    auto *frame = new QFrame(parent);
    frame->setProperty("section", true);
    return frame;
}

/// Creates a secondary text.
QLabel *muted(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setProperty("textRole", "muted");
    return label;
}

/// Creates a secondary text that explains something and may take several lines.
QLabel *note(const QString &text, QWidget *parent)
{
    auto *label = muted(text, parent);
    label->setWordWrap(true);
    return label;
}

/// Puts a widget in the middle of a row and keeps it from growing beyond a readable width.
QWidget *centred(QWidget *column, QWidget *parent)
{
    auto *row = new QWidget(parent);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    column->setMaximumWidth(ui::rem(52));
    layout->addStretch(1);
    layout->addWidget(column, 100);
    layout->addStretch(1);
    return row;
}

}  // namespace

/// Builds the window and keeps it in step with the sound server and the settings.
MixerWindow::MixerWindow(QApplication &app, audio::AudioService &audio)
    : m_app(app), m_audio(audio), m_roles(ui::roles(settings::load()))
{
    setWindowTitle(tr("Sound settings"));
    ui::applyTheme(m_app, m_roles);
    setMinimumSize(ui::rem(30), ui::rem(24));
    resize(ui::rem(40), ui::rem(48));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto *header = new QWidget;
    auto *top = new QHBoxLayout(header);
    top->setContentsMargins(ui::rem(), ui::rem(0.5), ui::rem(), 0);
    m_tabs = new QTabBar(header);
    m_tabs->setDrawBase(false);
    m_tabs->setExpanding(false);
    m_tabs->setUsesScrollButtons(false);
    m_tabs->setFocusPolicy(Qt::TabFocus);
    m_tabs->setAccessibleName(tr("Sections"));
    m_tabs->addTab(tr("Output"));
    m_tabs->addTab(tr("Input"));
    m_tabs->addTab(tr("Applications"));
    m_reset = new QPushButton(tr("Reset levels"), header);
    m_reset->setToolTip(tr("Reset all application volumes to 100% and unmute"));
    m_reset->setFocusPolicy(Qt::TabFocus);
    m_reset->setAutoDefault(true);
    // The row keeps its height while the button is hidden.
    QSizePolicy kept = m_reset->sizePolicy();
    kept.setRetainSizeWhenHidden(true);
    m_reset->setSizePolicy(kept);
    m_reset->hide();
    top->addWidget(m_tabs);
    top->addStretch(1);
    top->addWidget(m_reset);
    layout->addWidget(centred(header, this));
    connect(m_reset, &QPushButton::clicked, this, [this] { m_audio.resetApplications(); });

    m_pages = new QStackedWidget(this);
    for (int tab = OutputTab; tab <= ApplicationsTab; ++tab) {
        auto *page = new QScrollArea(m_pages);
        page->setFocusPolicy(Qt::NoFocus);
        page->setFrameShape(QFrame::NoFrame);
        page->setWidgetResizable(true);
        page->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_pages->addWidget(page);
    }
    layout->addWidget(m_pages, 1);
    connect(m_tabs, &QTabBar::currentChanged, this, [this](int tab) {
        m_pages->setCurrentIndex(tab);
        m_reset->setVisible(tab == ApplicationsTab);
        updateMeters();
    });
    // The usual shortcuts switch tabs from anywhere in the window.
    const auto step = [this](int by) {
        m_tabs->setCurrentIndex((m_tabs->currentIndex() + by + m_tabs->count()) % m_tabs->count());
    };
    for (const auto &[keys, by] : {std::pair{QKeySequence(Qt::CTRL | Qt::Key_Tab), 1},
                                   std::pair{QKeySequence(Qt::CTRL | Qt::Key_PageDown), 1},
                                   std::pair{QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Backtab), -1},
                                   // Wayland reports the key as Tab or Backtab depending on the layout.
                                   std::pair{QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab), -1},
                                   std::pair{QKeySequence(Qt::CTRL | Qt::Key_PageUp), -1}}) {
        connect(new QShortcut(keys, this), &QShortcut::activated, this, [step, by] { step(by); });
    }

    connect(&audio, &audio::AudioService::changed, this, &MixerWindow::refresh);
    // The popup may change the palette while this window is open.
    auto *watcher = new QFileSystemWatcher({settings::configDirectory()}, this);
    connect(watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        m_roles = ui::roles(settings::load());
        ui::applyTheme(m_app, m_roles);
        m_rebuild = true;
        refresh();
    });
    refresh();
}

/// Lists devices, ports and profiles with their names and availability.
QString MixerWindow::structure() const
{
    QString result;
    for (const auto direction : {audio::Direction::Output, audio::Direction::Input}) {
        for (const Device *device : devices(direction)) {
            result += QStringLiteral("d%1:%2:%3").arg(device->index()).arg(device->cardIndex()).arg(device->description());
            for (const auto *port : device->ports())
                result += port->description() + QString::number(port->availability());
        }
        result += QLatin1Char('|');
    }
    for (const Card *card : Context::instance()->cards()) {
        result += QStringLiteral("c%1:%2").arg(card->index()).arg(cardName(card));
        for (const Profile *profile : card->profiles())
            result += profile->name() + QString::number(profile->availability());
    }
    return result;
}

/// Brings the window up to date.
void MixerWindow::refresh()
{
    const QString now = structure();
    if (m_rebuild || now != m_structure) {
        // Rebuilding would close an open list under the pointer; try again once it is closed.
        if (QApplication::activePopupWidget()) {
            QTimer::singleShot(200, this, &MixerWindow::refresh);
            return;
        }
        m_structure = now;
        m_rebuild = false;
        rebuild();
    }

    for (const Row &row : std::as_const(m_rows)) {
        Device *device = findDevice(row.direction, row.index);
        if (!device)
            continue;
        const bool output = row.direction == audio::Direction::Output;
        const audio::Level level = audio::AudioService::level(device);
        const QString name = device->description();
        row.mute->showState(output ? audio::speakerGlyph(level) : audio::microphoneGlyph(level), level.muted,
                            level.muted ? tr("Unmute %1").arg(name) : tr("Mute %1").arg(name));
        row.slider->showValue(level.percent);
        row.slider->showMuted(level.muted);
        row.percent->setText(level.muted ? tr("Muted") : tr("%1%").arg(level.percent));
        const bool current = device == m_audio.defaultDevice(row.direction);
        // The button keeps the focus order stable only while it is shown.
        if (current && row.makeDefault->hasFocus())
            row.slider->setFocus(Qt::TabFocusReason);
        row.isDefault->setVisible(current);
        row.makeDefault->setVisible(!current);
        if (row.ports && !row.ports->view()->isVisible()) {
            row.ports->setCurrentIndex(static_cast<int>(device->activePortIndex()));
            row.ports->setToolTip(row.ports->currentText().toHtmlEscaped());
        }
    }
    for (auto *box : m_pages->findChildren<ui::Dropdown *>(QStringLiteral("profiles"))) {
        const Card *card = findCard(box->property("card").toUInt());
        if (!card || box->view()->isVisible())
            continue;
        box->setCurrentIndex(static_cast<int>(card->activeProfileIndex()));
        box->setToolTip(box->currentText().toHtmlEscaped());
    }
    // A headset may have changed its mode.
    updateMeters();
    m_apps->refresh();
    m_reset->setEnabled(m_audio.canResetApplications());

    // After a rebuild the controls get their names above, so the focus is restored last.
    if (!m_focused.isEmpty()) {
        for (QWidget *widget : m_pages->currentWidget()->findChildren<QWidget *>()) {
            if (widget->accessibleName() == m_focused)
                widget->setFocus(Qt::TabFocusReason);
        }
        m_focused.clear();
    }
}

/// Replaces the content of one tab; the old widgets may be the ones that asked for it.
QVBoxLayout *MixerWindow::newPage(int tab)
{
    auto *page = static_cast<QScrollArea *>(m_pages->widget(tab));
    const int position = page->verticalScrollBar()->value();
    if (QWidget *old = page->takeWidget()) {
        old->hide();
        old->deleteLater();
    }
    auto *column = new QWidget;
    auto *layout = new QVBoxLayout(column);
    layout->setContentsMargins(ui::rem(), ui::rem(0.8), ui::rem(), ui::rem());
    layout->setSpacing(ui::rem(0.6));
    layout->setAlignment(Qt::AlignTop);
    page->setWidget(centred(column, nullptr));
    // The range is known only after layout, so the position is restored then.
    QTimer::singleShot(0, page, [page, position] { page->verticalScrollBar()->setValue(position); });
    return layout;
}

/// Replaces all content and remembers the focused control.
void MixerWindow::rebuild()
{
    m_focused.clear();
    if (const QWidget *widget = QApplication::focusWidget(); widget && m_pages->isAncestorOf(widget))
        m_focused = widget->accessibleName();
    m_rows.clear();

    QSet<quint32> used;
    QVBoxLayout *outputs = nullptr;
    for (const auto direction : {audio::Direction::Output, audio::Direction::Input}) {
        const bool output = direction == audio::Direction::Output;
        QVBoxLayout *layout = newPage(output ? OutputTab : InputTab);
        if (output)
            outputs = layout;
        const auto list = devices(direction);
        // A card's profile is offered once per tab, on the first of its devices there.
        QSet<quint32> offered;
        for (const Device *device : list) {
            const quint32 card = device->cardIndex();
            const bool withProfile = findCard(card) && !offered.contains(card);
            offered.insert(card);
            addDevice(layout, direction, device->index(), withProfile, card);
        }
        used.unite(offered);
        if (!output && list.isEmpty())
            layout->addWidget(note(tr("No input device"), layout->parentWidget()));
    }

    // A card without any device, such as one switched off, is offered with the outputs so that
    // it can be switched on again.
    for (const Card *card : Context::instance()->cards()) {
        if (used.contains(card->index()))
            continue;
        auto *frame = block(outputs->parentWidget());
        auto *inner = new QVBoxLayout(frame);
        auto *name = new ui::ElidedLabel(frame);
        name->setFullText(cardName(card));
        inner->addWidget(name);
        addProfiles(inner, frame, card->index());
        outputs->addWidget(frame);
    }
    if (outputs->isEmpty())
        outputs->addWidget(note(tr("No output device"), outputs->parentWidget()));

    QVBoxLayout *layout = newPage(ApplicationsTab);
    auto *applications = block(layout->parentWidget());
    // The card is as tall as its list, not as tall as the window.
    applications->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    auto *inner = new QVBoxLayout(applications);
    m_apps = new popup::AppsSection(m_audio, m_roles, applications, false);
    inner->addWidget(m_apps);
    layout->addWidget(applications);

    // The new rows are filled by the caller; the meters start once the layout is in place.
    QTimer::singleShot(0, this, &MixerWindow::updateMeters);
}

/// Adds the block of a device: name and default, level, input meter, port and card profile.
void MixerWindow::addDevice(QVBoxLayout *layout, audio::Direction direction, quint32 index, bool withProfile,
                            quint32 card)
{
    const Device *device = findDevice(direction, index);
    const bool output = direction == audio::Direction::Output;
    const QString description = device->description();
    auto *frame = block(layout->parentWidget());
    auto *inner = new QVBoxLayout(frame);
    Row row{direction, index, {}, {}, {}, {}, {}, {}, {}, {}};

    // Nothing plugged in: the block stays usable but steps back, and says why.
    const bool absent = unplugged(device);
    frame->setProperty("dim", absent);

    // The name has a line of its own, so a narrow window wraps it instead of losing it.
    auto *name = new QLabel(description, frame);
    name->setTextFormat(Qt::PlainText);
    name->setWordWrap(true);
    inner->addWidget(name);
    auto *top = new QHBoxLayout;
    row.isDefault = muted(tr("Default"), frame);
    row.makeDefault = new QPushButton(tr("Set as default"), frame);
    row.makeDefault->setFocusPolicy(Qt::TabFocus);
    row.makeDefault->setAutoDefault(true);
    row.makeDefault->setAccessibleName(tr("Set %1 as default").arg(description));
    if (absent)
        top->addWidget(muted(tr("Not connected"), frame));
    top->addStretch(1);
    top->addWidget(row.isDefault);
    top->addWidget(row.makeDefault);
    inner->addLayout(top);

    auto *level = new QHBoxLayout;
    row.mute = new ui::MuteButton(m_roles, frame);
    row.slider = new ui::VolumeSlider(frame);
    row.slider->setAccessibleName(tr("Volume of %1").arg(description));
    row.percent = new QLabel(frame);
    row.percent->setMinimumWidth(ui::rem(3.6));
    row.percent->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    level->addWidget(row.mute);
    level->addWidget(row.slider, 1);
    level->addWidget(row.percent);
    inner->addLayout(level);

    if (!output) {
        row.meter = new LevelMeter(device->name(), m_roles, frame);
        row.meter->setAccessibleName(tr("Input level of %1").arg(description));
        row.meter->setToolTip(tr("Input level"));
        inner->addWidget(row.meter);
    }
    // The input a headset offers while it plays in high quality is a stand-in.
    if (!output && device->properties().value(QStringLiteral("bluez5.loopback")).toString() == QLatin1String("true"))
        inner->addWidget(note(tr("Headset mode turns on when an application starts recording; the level is shown then."), frame));

    const auto ports = device->ports();
    if (ports.size() > 1) {
        inner->addWidget(muted(tr("Port"), frame));
        row.ports = new ui::Dropdown(m_roles, frame);
        row.ports->setAccessibleName(tr("Port of %1").arg(description));
        for (int i = 0; i < ports.size(); ++i) {
            const bool available = ports[i]->availability() != Profile::Unavailable;
            row.ports->addItem(available ? ports[i]->description() : tr("%1 (unplugged)").arg(ports[i]->description()));
            if (!available)
                disableItem(row.ports, i);
        }
        connect(row.ports, &QComboBox::activated, this, [direction, index](int port) {
            if (Device *live = findDevice(direction, index))
                live->setActivePortIndex(static_cast<quint32>(port));
        });
        inner->addWidget(row.ports);
    }
    if (withProfile)
        row.profiles = addProfiles(inner, frame, card);

    connect(row.slider, &QSlider::valueChanged, this, [direction, index](int value) {
        if (Device *live = findDevice(direction, index))
            audio::AudioService::apply(live, audio::setPercent(value));
    });
    if (output) {
        ui::VolumeSlider *slider = row.slider;
        connect(slider, &ui::VolumeSlider::settled, this, [index, slider] {
            const Device *live = findDevice(audio::Direction::Output, index);
            if (live && !live->isMuted() && slider->value() > 0 && audio::loadPreferences().feedback)
                audio::playVolumeFeedback(live->name());
        });
    }
    connect(row.mute, &QToolButton::clicked, this, [direction, index] {
        if (Device *live = findDevice(direction, index))
            audio::AudioService::apply(live, audio::toggleMute(audio::AudioService::level(live)));
    });
    connect(row.makeDefault, &QPushButton::clicked, this, [this, direction, index] {
        if (Device *live = findDevice(direction, index))
            m_audio.select(direction, {live, -1, {}, false});
    });

    layout->addWidget(frame);
    m_rows.append(row);
}

/// Adds the profile choice of a card; unavailable profiles are listed but cannot be chosen.
ui::Dropdown *MixerWindow::addProfiles(QVBoxLayout *layout, QWidget *parent, quint32 card)
{
    const Card *current = findCard(card);
    layout->addWidget(muted(tr("Card profile"), parent));
    auto *box = new ui::Dropdown(m_roles, parent);
    box->setObjectName(QStringLiteral("profiles"));
    box->setProperty("card", card);
    box->setAccessibleName(tr("Profile of %1").arg(cardName(current)));
    const auto profiles = current->profiles();
    for (int i = 0; i < profiles.size(); ++i) {
        box->addItem(profiles[i]->description());
        box->setItemData(i, profiles[i]->description().toHtmlEscaped(), Qt::ToolTipRole);
        if (profiles[i]->availability() == Profile::Unavailable)
            disableItem(box, i);
    }
    connect(box, &QComboBox::activated, this, [card](int index) {
        if (Card *live = findCard(card))
            live->setActiveProfileIndex(static_cast<quint32>(index));
    });
    layout->addWidget(box);
    const auto onCard = [card](audio::Direction direction) {
        const auto list = devices(direction);
        return std::any_of(list.begin(), list.end(), [card](const Device *device) { return device->cardIndex() == card; });
    };
    if (onCard(audio::Direction::Output) && onCard(audio::Direction::Input))
        layout->addWidget(note(tr("Applies to the whole card, its output and input."), parent));
    return box;
}

/// Records input levels only while the window is on screen.
void MixerWindow::updateMeters()
{
    const bool active = windowHandle() && windowHandle()->isExposed() && !isMinimized()
                        && m_tabs->currentIndex() == InputTab;
    for (const Row &row : std::as_const(m_rows)) {
        if (!row.meter)
            continue;
        const Device *device = findDevice(row.direction, row.index);
        row.meter->setActive(active && device && !idleHeadsetInput(device));
    }
}

/// Starts following the exposure of the native window.
void MixerWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    windowHandle()->installEventFilter(this);
}

/// Updates the meters when the window appears, is covered or leaves the screen.
bool MixerWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == windowHandle() && event->type() == QEvent::Expose)
        QTimer::singleShot(0, this, &MixerWindow::updateMeters);
    return QWidget::eventFilter(watched, event);
}

/// Closes on Escape.
void MixerWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape)
        close();
    else
        QWidget::keyPressEvent(event);
}

}  // namespace mixer
