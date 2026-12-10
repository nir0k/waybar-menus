#include "modules/time/page.h"

#include "core/icons.h"
#include "core/widgets.h"
#include "modules/time/calendar_grid.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace clk {
namespace {

/// How often the clock is read.
constexpr int kIntervalMs = 500;
/// Holidays listed under the calendar before the rest is only counted.
constexpr int kListed = 10;

/// Adds a card to the page and returns its layout.
QVBoxLayout *card(QWidget *page)
{
    auto *frame = new QFrame(page);
    frame->setProperty("section", true);
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(ui::rem(0.9), ui::rem(0.6), ui::rem(0.9), ui::rem(0.7));
    layout->setSpacing(ui::rem(0.35));
    page->layout()->addWidget(frame);
    return layout;
}

/// Creates a secondary label.
QLabel *muted(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setProperty("textRole", "muted");
    return label;
}

}  // namespace

/// Builds the header and the cards.
Page::Page(const ui::Roles &roles, QWidget *parent) : popup::Page(parent), m_roles(roles), m_preferences(loadPreferences())
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(ui::rem(0.6));

    const auto button = [this](const QString &glyph, const QString &name, QWidget *owner) {
        auto *result = new QToolButton(owner);
        result->setIcon(ui::glyphIcon(glyph, m_roles.onSurfaceVariant, ui::rem(1.25)));
        result->setToolTip(name);
        result->setAccessibleName(name);
        result->setFocusPolicy(Qt::TabFocus);
        return result;
    };

    auto *header = new QHBoxLayout;
    auto *clock = new QVBoxLayout;
    clock->setSpacing(0);
    m_time = new QLabel(this);
    m_time->setStyleSheet(QStringLiteral("font-size: %1px; font-weight: 600;").arg(ui::rem(2.4)));
    m_date = muted(QString(), this);
    clock->addWidget(m_time);
    clock->addWidget(m_date);
    auto *settings = button(QStringLiteral("Settings"), tr("Settings"), this);
    auto *close = button(QStringLiteral("Close"), tr("Close"), this);
    header->addLayout(clock, 1);
    header->addWidget(settings, 0, Qt::AlignTop);
    header->addWidget(close, 0, Qt::AlignTop);
    layout->addLayout(header);
    connect(settings, &QToolButton::clicked, this, &popup::Page::settingsRequested);
    connect(close, &QToolButton::clicked, this, &popup::Page::closeRequested);

    // The second clock first, then the others, each once.
    QList<QByteArray> ids;
    if (!m_preferences.secondZone.isEmpty())
        ids.append(m_preferences.secondZone);
    for (const QString &zone : std::as_const(m_preferences.zones)) {
        if (!ids.contains(zone.toLatin1()))
            ids.append(zone.toLatin1());
    }
    ids.removeIf([](const QByteArray &id) { return !QTimeZone(id).isValid(); });
    if (!ids.isEmpty()) {
        QVBoxLayout *box = card(this);
        QWidget *frame = box->parentWidget();
        for (const QByteArray &id : std::as_const(ids)) {
            auto *line = new QHBoxLayout;
            line->setSpacing(ui::rem(0.8));
            auto *name = new ui::ElidedLabel(frame);
            name->setFullText(zoneCity(id));
            Row row{id, new QLabel(frame), muted(QString(), frame)};
            line->addWidget(name, 1);
            line->addWidget(row.difference);
            line->addWidget(row.time);
            box->addLayout(line);
            m_rows.append(row);
        }
    }

    QVBoxLayout *calendar = card(this);
    QWidget *frame = calendar->parentWidget();
    auto *navigation = new QHBoxLayout;
    auto *previous = button(QStringLiteral("ChevronLeft"), tr("Previous month"), frame);
    auto *next = button(QStringLiteral("ChevronRight"), tr("Next month"), frame);
    m_title = new QLabel(frame);
    m_title->setProperty("textRole", "section");
    m_todayButton = new QToolButton(frame);
    m_todayButton->setText(tr("Today"));
    m_todayButton->setFocusPolicy(Qt::TabFocus);
    // The title takes what the buttons leave, so a long month name is never cut.
    navigation->addWidget(m_title, 1);
    navigation->addWidget(m_todayButton);
    navigation->addWidget(previous);
    navigation->addWidget(next);
    calendar->addLayout(navigation);
    m_grid = new CalendarGrid(m_roles, frame);
    m_grid->setFixedHeight(m_grid->sizeHint().height());
    calendar->addWidget(m_grid);
    m_holidayList = new QVBoxLayout;
    m_holidayList->setSpacing(ui::rem(0.2));
    calendar->addLayout(m_holidayList);

    connect(previous, &QToolButton::clicked, this, [this] { step(-1); });
    connect(next, &QToolButton::clicked, this, [this] { step(1); });
    connect(m_todayButton, &QToolButton::clicked, this, [this] {
        m_month = QDate(m_today.year(), m_today.month(), 1);
        showMonth();
    });
    connect(m_grid, &CalendarGrid::stepRequested, this, &Page::step);

    connect(&m_timer, &QTimer::timeout, this, &Page::refresh);
    m_timer.start(kIntervalMs);
    refresh();
}

/// Reads the clock.
void Page::refresh()
{
    const QDateTime now = QDateTime::currentDateTime();
    m_time->setText(timeText(now.time(), m_preferences.hour12));
    for (const Row &row : std::as_const(m_rows)) {
        const QTimeZone zone(row.id);
        const QDateTime there = now.toTimeZone(zone);
        row.time->setText(timeText(there.time(), m_preferences.hour12));
        const int minutes = offsetMinutes(now, zone);
        QString difference = minutes == 0 ? tr("same time") : tr("%1 h").arg(offsetText(minutes));
        if (there.date() > now.date())
            difference = tr("tomorrow") + QStringLiteral(", ") + difference;
        else if (there.date() < now.date())
            difference = tr("yesterday") + QStringLiteral(", ") + difference;
        row.difference->setText(difference);
    }
    if (now.date() == m_today)
        return;
    // A shown current month follows the day over midnight; a browsed one stays.
    const bool follow = !m_today.isValid() || (m_month.month() == m_today.month() && m_month.year() == m_today.year());
    m_today = now.date();
    if (follow)
        m_month = QDate(m_today.year(), m_today.month(), 1);
    m_date->setText(QLocale().toString(m_today, QLocale::LongFormat));
    showMonth();
}

/// Moves through the months.
void Page::step(int months)
{
    m_month = m_month.addMonths(months);
    showMonth();
}

/// Reads the holidays of the weeks on screen and lists those of the month.
void Page::showMonth()
{
    const Qt::DayOfWeek first = firstDay(m_preferences.weekStart);
    const QList<QDate> days = monthGrid(m_month, first);
    const auto holidays = holidaysBetween(m_preferences.regions, days.first(), days.last(), m_preferences.observances);
    m_grid->setMonth(m_month, m_today, first, m_preferences.weekNumbers, holidays);
    // Some languages write months in small letters, which reads wrong in a title.
    QString title = QLocale().standaloneMonthName(m_month.month()) + QLatin1Char(' ') + QString::number(m_month.year());
    title[0] = title[0].toUpper();
    m_title->setText(title);
    m_todayButton->setVisible(m_month.month() != m_today.month() || m_month.year() != m_today.year());

    while (QLayoutItem *item = m_holidayList->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }
    // A holiday of several days takes one line.
    struct Entry {
        QString name;
        QString country;
        QList<int> days;
    };
    QList<Entry> entries;
    for (auto day = holidays.cbegin(); day != holidays.cend(); ++day) {
        if (day.key().month() != m_month.month())
            continue;
        for (const Holiday &holiday : day.value()) {
            auto entry = std::find_if(entries.begin(), entries.end(), [&](const Entry &other) {
                return other.name == holiday.name && other.country == holiday.country;
            });
            if (entry == entries.end())
                entry = entries.insert(entries.end(), {holiday.name, holiday.country, {}});
            entry->days.append(day.key().day());
        }
    }

    QWidget *frame = m_grid->parentWidget();
    for (const Entry &entry : std::as_const(entries).first(std::min<qsizetype>(entries.size(), kListed))) {
        auto *line = new QWidget(frame);
        auto *row = new QHBoxLayout(line);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(ui::rem(0.6));
        auto *date = muted(dayRanges(entry.days), line);
        date->setMinimumWidth(ui::rem(3));
        auto *name = new ui::ElidedLabel(line);
        name->setFullText(entry.name);
        row->addWidget(date);
        row->addWidget(name, 1);
        row->addWidget(muted(entry.country, line));
        m_holidayList->addWidget(line);
        line->show();
    }
    if (entries.size() > kListed)
        m_holidayList->addWidget(muted(tr("and %1 more").arg(entries.size() - kListed), frame));
}

/// Handles the calendar keys.
void Page::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_PageUp) {
        step(-1);
    } else if (event->key() == Qt::Key_PageDown) {
        step(1);
    } else if (event->key() == Qt::Key_Home) {
        m_month = QDate(m_today.year(), m_today.month(), 1);
        showMonth();
    } else {
        popup::Page::keyPressEvent(event);
    }
}

}  // namespace clk
