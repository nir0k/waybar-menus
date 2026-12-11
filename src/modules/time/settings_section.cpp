#include "modules/time/settings_section.h"

#include "core/icons.h"
#include "core/widgets.h"
#include "modules/time/holidays.h"
#include "modules/time/preferences.h"

#include <QCompleter>
#include <QAbstractItemView>
#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QToolButton>
#include <QVBoxLayout>

#include <functional>

namespace clk {
namespace {

/// Stores a change and tells the form.
void change(ui::SettingsForm &view, const std::function<void(Preferences &)> &apply)
{
    Preferences preferences = loadPreferences();
    apply(preferences);
    savePreferences(preferences);
    emit view.preferencesChanged();
}

/// Adds a labelled text field.
QLineEdit *field(QVBoxLayout *section, const QString &name)
{
    QWidget *frame = section->parentWidget();
    auto *label = new QLabel(name, frame);
    label->setProperty("textRole", "muted");
    auto *edit = new QLineEdit(frame);
    edit->setAccessibleName(name);
    section->addWidget(label);
    section->addWidget(edit);
    return edit;
}

/// Adds a field that offers the choices containing the typed text and calls `pick` with the key
/// of the chosen one; `titles` maps what is shown to that key.
QLineEdit *search(ui::SettingsForm &view, QVBoxLayout *section, const QString &name, const QMap<QString, QString> &titles,
                  std::function<void(const QString &)> pick)
{
    QLineEdit *edit = field(section, name);
    edit->setPlaceholderText(QCoreApplication::translate("clk::Settings", "Type to search"));
    auto *completer = new QCompleter(titles.keys(), edit);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    edit->setCompleter(completer);
    // The list is a window of its own, styled by this name.
    completer->popup()->setObjectName(QStringLiteral("completions"));
    const auto apply = [titles, pick](const QString &text) {
        if (titles.contains(text))
            pick(titles.value(text));
    };
    // Queued: the choice rebuilds the form that owns the completer.
    QObject::connect(completer, qOverload<const QString &>(&QCompleter::activated), &view, apply, Qt::QueuedConnection);
    QObject::connect(edit, &QLineEdit::returnPressed, &view, [edit, apply] { apply(edit->text()); }, Qt::QueuedConnection);
    return edit;
}

/// Adds a row with a button that removes the item.
void removableRow(ui::SettingsForm &view, QVBoxLayout *section, const QString &title, std::function<void()> remove)
{
    QWidget *frame = section->parentWidget();
    auto *row = new QHBoxLayout;
    row->addWidget(new QLabel(title, frame), 1);
    const QString name = QCoreApplication::translate("clk::Settings", "Remove %1").arg(title);
    auto *button = new QToolButton(frame);
    button->setIcon(ui::glyphIcon(QStringLiteral("Close"), view.roles().onSurfaceVariant, ui::rem(1)));
    button->setToolTip(name);
    button->setAccessibleName(name);
    row->addWidget(button);
    section->addLayout(row);
    QObject::connect(button, &QToolButton::clicked, &view, remove);
}

/// Adds a check box bound to a preference.
void check(ui::SettingsForm &view, QVBoxLayout *section, const QString &name, bool Preferences::*member)
{
    auto *box = new ui::CheckBox(view.roles(), name, section->parentWidget());
    box->setChecked(loadPreferences().*member);
    section->addWidget(box);
    QObject::connect(box, &QCheckBox::clicked, &view, [&view, member](bool checked) {
        change(view, [member, checked](Preferences &p) { p.*member = checked; });
    });
}

/// Returns the zones by the name shown in the search.
QMap<QString, QString> zoneTitles()
{
    QMap<QString, QString> titles;
    for (const QByteArray &id : QTimeZone::availableTimeZoneIds()) {
        // The rest are old aliases and fixed offsets.
        if (id.contains('/') && !id.startsWith("Etc/"))
            titles.insert(QString::fromLatin1(id).replace(QLatin1Char('_'), QLatin1Char(' ')), QString::fromLatin1(id));
    }
    titles.insert(QStringLiteral("UTC"), QStringLiteral("UTC"));
    return titles;
}

/// Fills the form with the bar, the zones, the calendar and the holidays.
void build(ui::SettingsForm &view)
{
    const Preferences stored = loadPreferences();
    const QDateTime now = QDateTime::currentDateTime();
    const QMap<QString, QString> zones = zoneTitles();

    QVBoxLayout *bar = view.addSection(QCoreApplication::translate("clk::Settings", "Clock in the bar"));
    QStringList formats;
    for (const DateFormat format : {DateFormat::MonthDay, DateFormat::DayMonth, DateFormat::WeekdayDayMonth, DateFormat::Numeric})
        formats.append(dateText(now.date(), format));
    view.addChoice(bar, QCoreApplication::translate("clk::Settings", "Date format"), formats, static_cast<int>(stored.dateFormat), [](int i) {
        Preferences p = loadPreferences();
        p.dateFormat = static_cast<DateFormat>(i);
        savePreferences(p);
    });
    view.addChoice(bar, QCoreApplication::translate("clk::Settings", "Time format"),
                   {QCoreApplication::translate("clk::Settings", "24-hour"), QCoreApplication::translate("clk::Settings", "12-hour")},
                   stored.hour12 ? 1 : 0, [](int i) {
                       Preferences p = loadPreferences();
                       p.hour12 = i == 1;
                       savePreferences(p);
                   });

    QVBoxLayout *second = view.addSection(QCoreApplication::translate("clk::Settings", "Second clock"));
    if (!stored.secondZone.isEmpty()) {
        removableRow(view, second, QString::fromLatin1(stored.secondZone).replace(QLatin1Char('_'), QLatin1Char(' ')), [&view] {
            change(view, [](Preferences &p) { p.secondZone.clear(); });
        });
    }
    search(view, second, QCoreApplication::translate("clk::Settings", "Time zone"), zones, [&view](const QString &id) {
        change(view, [id](Preferences &p) { p.secondZone = id.toLatin1(); });
    });
    if (!stored.secondZone.isEmpty()) {
        QLineEdit *label = field(second, QCoreApplication::translate("clk::Settings", "Label"));
        label->setMaxLength(16);
        label->setText(stored.secondLabel);
        label->setPlaceholderText(zoneAbbreviation(now, stored.secondZone));
        // Saved without rebuilding the form, which would take the focus from the next field.
        QObject::connect(label, &QLineEdit::textEdited, &view, [](const QString &text) {
            Preferences p = loadPreferences();
            p.secondLabel = text.trimmed();
            savePreferences(p);
        });
        check(view, second, QCoreApplication::translate("clk::Settings", "Show in the bar"), &Preferences::barSecond);
    }

    QVBoxLayout *others = view.addSection(QCoreApplication::translate("clk::Settings", "More time zones in the popup"));
    for (const QString &zone : stored.zones) {
        removableRow(view, others, QString(zone).replace(QLatin1Char('_'), QLatin1Char(' ')), [&view, zone] {
            change(view, [zone](Preferences &p) { p.zones.removeAll(zone); });
        });
    }
    search(view, others, QCoreApplication::translate("clk::Settings", "Add a time zone"), zones, [&view](const QString &id) {
        change(view, [id](Preferences &p) {
            if (!p.zones.contains(id))
                p.zones.append(id);
        });
    });

    QVBoxLayout *calendar = view.addSection(QCoreApplication::translate("clk::Settings", "Calendar"));
    view.addChoice(calendar, QCoreApplication::translate("clk::Settings", "First day of the week"),
                   {QCoreApplication::translate("clk::Settings", "As the system"), QCoreApplication::translate("clk::Settings", "Monday"),
                    QCoreApplication::translate("clk::Settings", "Sunday")},
                   static_cast<int>(stored.weekStart), [](int i) {
                       Preferences p = loadPreferences();
                       p.weekStart = static_cast<WeekStart>(i);
                       savePreferences(p);
                   });
    check(view, calendar, QCoreApplication::translate("clk::Settings", "Week numbers"), &Preferences::weekNumbers);

    QVBoxLayout *holidays = view.addSection(QCoreApplication::translate("clk::Settings", "Holidays"));
    for (const QString &code : stored.regions) {
        removableRow(view, holidays, holidayRegionTitle(code), [&view, code] {
            change(view, [code](Preferences &p) { p.regions.removeAll(code); });
        });
    }
    QMap<QString, QString> regions;
    for (const QString &code : holidayRegions())
        regions.insert(holidayRegionTitle(code), code);
    search(view, holidays, QCoreApplication::translate("clk::Settings", "Add a holiday calendar"), regions, [&view](const QString &code) {
        change(view, [code](Preferences &p) {
            if (!p.regions.contains(code))
                p.regions.append(code);
        });
    });
    view.addChoice(holidays, QCoreApplication::translate("clk::Settings", "Marked days"),
                   {QCoreApplication::translate("clk::Settings", "Days off only"), QCoreApplication::translate("clk::Settings", "All holidays and observances")},
                   stored.observances ? 1 : 0, [](int i) {
                       Preferences p = loadPreferences();
                       p.observances = i == 1;
                       savePreferences(p);
                   });
    view.addNote(holidays, QCoreApplication::translate("clk::Settings", "Working days moved by a government decree may be missing."));
}

}  // namespace

/// Returns the "Time" section.
ui::SettingsTab settingsTab()
{
    return {"time", [] { return QCoreApplication::translate("clk::Settings", "Time"); }, build, QStringLiteral("Time")};
}

}  // namespace clk
