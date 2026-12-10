#include "core/settings_view.h"

#include "core/icons.h"
#include "core/settings.h"

#include <QHBoxLayout>
#include <QToolButton>
#include <QVBoxLayout>

namespace popup {

/// Builds the header and the shared section from the stored appearance.
SettingsView::SettingsView(const ui::Roles &roles, bool columns, QWidget *parent) : QWidget(parent), m_roles(roles)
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

    m_sections = new QBoxLayout(columns ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
    m_sections->setSpacing(ui::rem(0.6));
    layout->addLayout(m_sections);

    const settings::Appearance stored = settings::load();
    QVBoxLayout *general = addSection(tr("General"));
    addChoice(general, tr("Popup position"),
              {tr("Top right"), tr("Top left"), tr("Top centre"), tr("Bottom right"), tr("Bottom left")},
              static_cast<int>(stored.position), [](int i) {
                  settings::Appearance a = settings::load();
                  a.position = static_cast<settings::Position>(i);
                  settings::save(a);
              });
    addChoice(general, tr("Bar icons"), {tr("Nerd Font"), tr("Built-in")}, static_cast<int>(stored.barIcons), [](int i) {
        settings::Appearance a = settings::load();
        a.barIcons = static_cast<settings::BarIcons>(i);
        settings::save(a);
    });

    QStringList titles;
    int current = 0;
    for (const ui::Palette &candidate : ui::kPalettes) {
        if (stored.palette == QLatin1String(candidate.id))
            current = static_cast<int>(titles.size());
        titles.append(QString::fromLatin1(candidate.title));
    }
    addChoice(general, tr("Palette"), titles, current, [](int i) {
        settings::Appearance a = settings::load();
        a.palette = QString::fromLatin1(ui::kPalettes[static_cast<std::size_t>(i)].id);
        settings::save(a);
    });

    // A palette with one variant shows it and says why the mode cannot be chosen.
    const ui::Palette &chosen = ui::palette(stored.palette);
    const bool both = chosen.light && chosen.dark;
    const int mode = both ? static_cast<int>(stored.theme) : static_cast<int>(chosen.dark ? settings::ThemeMode::Dark
                                                                                         : settings::ThemeMode::Light);
    auto *modes = addChoice(general, tr("Mode"), {tr("Follow the system"), tr("Light"), tr("Dark")}, mode,
                            [](int i) {
        settings::Appearance a = settings::load();
        a.theme = static_cast<settings::ThemeMode>(i);
        settings::save(a);
    });
    modes->setEnabled(both);
    if (!both) {
        addNote(general, chosen.dark ? tr("This palette has only a dark variant.") : tr("This palette has only a light variant."));
    }
}

/// Appends a titled section and returns the layout its rows go into.
QVBoxLayout *SettingsView::addSection(const QString &title)
{
    auto *section = new QFrame(this);
    section->setProperty("section", true);
    auto *rows = new QVBoxLayout(section);
    rows->setContentsMargins(ui::rem(0.9), ui::rem(0.7), ui::rem(0.9), ui::rem(0.8));
    auto *label = new QLabel(title, section);
    label->setProperty("textRole", "section");
    rows->addWidget(label);
    // Side by side, a shorter section keeps its own height.
    m_sections->addWidget(section, 1, m_sections->direction() == QBoxLayout::LeftToRight ? Qt::AlignTop : Qt::Alignment());
    return rows;
}

/// Adds a labelled drop-down; the item order matches the order of the stored enumerators.
ui::Dropdown *SettingsView::addChoice(QVBoxLayout *section, const QString &name, const QStringList &items, int current,
                                      std::function<void(int)> assign)
{
    QWidget *frame = section->parentWidget();
    auto *label = new QLabel(name, frame);
    label->setProperty("textRole", "muted");
    auto *box = new ui::Dropdown(m_roles, frame);
    box->addItems(items);
    box->setCurrentIndex(current);
    box->setAccessibleName(name);
    section->addWidget(label);
    section->addWidget(box);
    connect(box, &QComboBox::activated, this, [this, assign](int index) {
        assign(index);
        emit preferencesChanged();
    });
    return box;
}

/// Adds an explaining line under the previous row.
void SettingsView::addNote(QVBoxLayout *section, const QString &text)
{
    auto *note = new QLabel(text, section->parentWidget());
    note->setProperty("textRole", "muted");
    note->setWordWrap(true);
    section->addWidget(note);
}

}  // namespace popup
