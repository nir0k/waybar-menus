#include "core/settings_form.h"

#include "core/settings.h"

#include <QCoreApplication>
#include <QVBoxLayout>

namespace ui {

/// Creates an empty form with its cards stacked from the top.
SettingsForm::SettingsForm(const Roles &roles, QWidget *parent) : QWidget(parent), m_roles(roles)
{
    auto *layout = new QVBoxLayout(this);
    // Only the gaps to the section list and the scroll bar; the popup card has its own margins.
    layout->setContentsMargins(rem(0.6), 0, rem(0.4), 0);
    layout->setSpacing(rem(0.6));
    layout->setAlignment(Qt::AlignTop);
}

/// Adds the popup position, bar icons, palette and mode.
void addGeneralSettings(SettingsForm &form)
{
    const settings::Appearance stored = settings::load();
    QVBoxLayout *general = form.addSection();
    form.addChoice(general, QCoreApplication::translate("ui::General", "Popup position"),
              {QCoreApplication::translate("ui::General", "Top right"), QCoreApplication::translate("ui::General", "Top left"), QCoreApplication::translate("ui::General", "Top centre"), QCoreApplication::translate("ui::General", "Bottom right"), QCoreApplication::translate("ui::General", "Bottom left")},
              static_cast<int>(stored.position), [](int i) {
                  settings::Appearance a = settings::load();
                  a.position = static_cast<settings::Position>(i);
                  settings::save(a);
              });
    form.addChoice(general, QCoreApplication::translate("ui::General", "Bar icons"), {QCoreApplication::translate("ui::General", "Nerd Font"), QCoreApplication::translate("ui::General", "Built-in")}, static_cast<int>(stored.barIcons), [](int i) {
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
    form.addChoice(general, QCoreApplication::translate("ui::General", "Palette"), titles, current, [](int i) {
        settings::Appearance a = settings::load();
        a.palette = QString::fromLatin1(ui::kPalettes[static_cast<std::size_t>(i)].id);
        settings::save(a);
    });

    // A palette with one variant shows it and says why the mode cannot be chosen.
    const ui::Palette &chosen = ui::palette(stored.palette);
    const bool both = chosen.light && chosen.dark;
    const int mode = both ? static_cast<int>(stored.theme) : static_cast<int>(chosen.dark ? settings::ThemeMode::Dark
                                                                                         : settings::ThemeMode::Light);
    auto *modes = form.addChoice(general, QCoreApplication::translate("ui::General", "Mode"), {QCoreApplication::translate("ui::General", "Follow the system"), QCoreApplication::translate("ui::General", "Light"), QCoreApplication::translate("ui::General", "Dark")}, mode,
                            [](int i) {
        settings::Appearance a = settings::load();
        a.theme = static_cast<settings::ThemeMode>(i);
        settings::save(a);
    });
    modes->setEnabled(both);
    if (!both) {
        form.addNote(general, chosen.dark ? QCoreApplication::translate("ui::General", "This palette has only a dark variant.") : QCoreApplication::translate("ui::General", "This palette has only a light variant."));
    }

    // Each language is named in itself, so it can be found from any other.
    form.addChoice(general, QCoreApplication::translate("ui::General", "Language"),
                   {QCoreApplication::translate("ui::General", "System"), QStringLiteral("English"), QStringLiteral("Русский")},
                   static_cast<int>(stored.language), [](int i) {
                       settings::Appearance a = settings::load();
                       a.language = static_cast<settings::Language>(i);
                       settings::save(a);
                   });
}

/// Appends a titled section and returns the layout its rows go into.
QVBoxLayout *SettingsForm::addSection(const QString &title)
{
    auto *section = new QFrame(this);
    section->setProperty("section", true);
    auto *rows = new QVBoxLayout(section);
    rows->setContentsMargins(ui::rem(0.9), ui::rem(0.7), ui::rem(0.9), ui::rem(0.8));
    if (!title.isEmpty()) {
        auto *label = new QLabel(title, section);
        label->setProperty("textRole", "section");
        rows->addWidget(label);
    }
    layout()->addWidget(section);
    return rows;
}

/// Adds a labelled drop-down; the item order matches the order of the stored enumerators.
Dropdown *SettingsForm::addChoice(QVBoxLayout *section, const QString &name, const QStringList &items, int current,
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
void SettingsForm::addNote(QVBoxLayout *section, const QString &text)
{
    auto *note = new QLabel(text, section->parentWidget());
    note->setProperty("textRole", "muted");
    note->setWordWrap(true);
    section->addWidget(note);
}

}  // namespace ui
