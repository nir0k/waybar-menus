#include "popup/settings_view.h"

#include "ui/icons.h"

#include <QHBoxLayout>
#include <QToolButton>
#include <QVBoxLayout>

#include <functional>

namespace popup {

/// Builds the page from the stored preferences.
SettingsView::SettingsView(const ui::Roles &roles, QWidget *parent) : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(ui::rem(0.6));

    auto *header = new QHBoxLayout;
    const auto headerButton = [this, &roles](const QString &glyph, const QString &name) {
        auto *button = new QToolButton(this);
        button->setIcon(ui::glyphIcon(glyph, roles.onSurfaceVariant, ui::rem(1.25)));
        button->setToolTip(name);
        button->setAccessibleName(name);
        button->setFocusPolicy(Qt::TabFocus);
        return button;
    };
    auto *back = headerButton(QStringLiteral("Back"), tr("Back"));
    auto *title = new QLabel(tr("Settings"), this);
    title->setProperty("textRole", "section");
    auto *close = headerButton(QStringLiteral("Close"), tr("Close"));
    header->addWidget(back);
    header->addWidget(title, 1);
    header->addWidget(close);
    layout->addLayout(header);
    connect(back, &QToolButton::clicked, this, &SettingsView::backRequested);
    connect(close, &QToolButton::clicked, this, &SettingsView::closeRequested);

    auto *section = new QFrame(this);
    section->setProperty("section", true);
    auto *rows = new QVBoxLayout(section);
    rows->setContentsMargins(ui::rem(0.9), ui::rem(0.7), ui::rem(0.9), ui::rem(0.8));
    layout->addWidget(section);

    const settings::Preferences stored = settings::load();
    // Adds a labelled drop-down; the item order matches the order of the stored enumerators.
    const auto addChoice = [this, &roles, section, rows](const QString &name, const QStringList &items, int current,
                                                         std::function<void(settings::Preferences &, int)> assign) {
        auto *label = new QLabel(name, section);
        label->setProperty("textRole", "muted");
        auto *box = new ui::Dropdown(roles, section);
        box->addItems(items);
        box->setCurrentIndex(current);
        box->setAccessibleName(name);
        rows->addWidget(label);
        rows->addWidget(box);
        connect(box, &QComboBox::activated, this, [this, assign](int index) {
            settings::Preferences preferences = settings::load();
            assign(preferences, index);
            settings::save(preferences);
            emit preferencesChanged();
        });
        return box;
    };

    addChoice(tr("Popup position"), {tr("Top right"), tr("Top left"), tr("Top centre"), tr("Bottom right"), tr("Bottom left")},
              static_cast<int>(stored.position),
              [](settings::Preferences &p, int i) { p.position = static_cast<settings::Position>(i); });
    addChoice(tr("Speaker in the bar"), {tr("Icon and percent"), tr("Icon only")}, static_cast<int>(stored.speaker),
              [](settings::Preferences &p, int i) { p.speaker = static_cast<settings::SpeakerStyle>(i); });
    addChoice(tr("Bar icons"), {tr("Nerd Font"), tr("Built-in")}, static_cast<int>(stored.barIcons),
              [](settings::Preferences &p, int i) { p.barIcons = static_cast<settings::BarIcons>(i); });
    addChoice(tr("Volume notification"), {tr("On"), tr("Off")}, stored.osd ? 0 : 1,
              [](settings::Preferences &p, int i) { p.osd = i == 0; });
    auto *place = new QLabel(tr("The notification service decides where it appears."), section);
    place->setProperty("textRole", "muted");
    place->setWordWrap(true);
    rows->addWidget(place);
    addChoice(tr("Slider volume sound"), {tr("On"), tr("Off")}, stored.feedback ? 0 : 1,
              [](settings::Preferences &p, int i) { p.feedback = i == 0; });

    QStringList titles;
    int current = 0;
    for (const ui::Palette &candidate : ui::kPalettes) {
        if (stored.palette == QLatin1String(candidate.id))
            current = static_cast<int>(titles.size());
        titles.append(QString::fromLatin1(candidate.title));
    }
    addChoice(tr("Palette"), titles, current, [](settings::Preferences &p, int i) {
        p.palette = QString::fromLatin1(ui::kPalettes[static_cast<std::size_t>(i)].id);
    });

    // A palette with one variant shows it and says why the mode cannot be chosen.
    const ui::Palette &chosen = ui::palette(stored.palette);
    const bool both = chosen.light && chosen.dark;
    const int mode = both ? static_cast<int>(stored.theme) : static_cast<int>(chosen.dark ? settings::ThemeMode::Dark
                                                                                         : settings::ThemeMode::Light);
    auto *modes = addChoice(tr("Mode"), {tr("Follow the system"), tr("Light"), tr("Dark")}, mode,
                            [](settings::Preferences &p, int i) { p.theme = static_cast<settings::ThemeMode>(i); });
    modes->setEnabled(both);
    if (!both) {
        auto *reason = new QLabel(chosen.dark ? tr("This palette has only a dark variant.")
                                              : tr("This palette has only a light variant."),
                                  section);
        reason->setProperty("textRole", "muted");
        reason->setWordWrap(true);
        rows->addWidget(reason);
    }
}

}  // namespace popup
