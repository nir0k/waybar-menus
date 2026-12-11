#include "modules/bluetooth/widgets.h"

#include "core/icons.h"
#include "modules/bluetooth/state.h"

#include <QCoreApplication>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>

namespace bt {
namespace {

/// Draws a glyph into a label at twice the density.
void setGlyph(QLabel *label, const QString &name, const QColor &color, int size)
{
    label->setPixmap(ui::glyphIcon(name, color, size).pixmap(QSize(size, size), 2.0));
}

/// Creates a label for text that may come from another machine.
QLabel *plain(const QString &role, QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setTextFormat(Qt::PlainText);
    label->setProperty("textRole", role);
    return label;
}

/// Lets a run without spaces break, so that a long name cannot widen or overflow the card.
QString softBreaks(const QString &text)
{
    constexpr int kRun = 16;
    QString result;
    int run = 0;
    for (const QChar symbol : text) {
        if (symbol.isSpace()) {
            run = 0;
        } else if (run >= kRun && !symbol.isLowSurrogate()) {
            result += QChar(0x200b);
            run = 0;
        }
        result += symbol;
        ++run;
    }
    return result;
}

}  // namespace

/// Creates a wrapping label.
WrapLabel::WrapLabel(QWidget *parent) : QLabel(parent)
{
    setTextFormat(Qt::PlainText);
    setWordWrap(true);
}

/// Shows the text.
void WrapLabel::setContent(const QString &text)
{
    setText(softBreaks(text));
}

/// Creates a switch that Space toggles.
Switch::Switch(const ui::Roles &roles, QWidget *parent) : QAbstractButton(parent), m_roles(roles)
{
    setCheckable(true);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
}

/// Returns the size.
QSize Switch::sizeHint() const
{
    return {ui::rem(3.2), ui::rem(1.8)};
}

/// Draws the switch.
void Switch::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF track = QRectF(rect()).adjusted(3, 3, -3, -3);
    const qreal radius = track.height() / 2;
    painter.setOpacity(isEnabled() ? 1.0 : 0.45);
    painter.setPen(QPen(isChecked() ? m_roles.primary : m_roles.onSurfaceVariant, 1.5));
    painter.setBrush(isChecked() ? QBrush(m_roles.primary) : QBrush(Qt::NoBrush));
    painter.drawRoundedRect(track, radius, radius);
    const qreal knob = track.height() - 6;
    const qreal x = isChecked() ? track.right() - knob - 3 : track.left() + 3;
    painter.setPen(Qt::NoPen);
    painter.setBrush(isChecked() ? m_roles.onPrimary : m_roles.onSurfaceVariant);
    painter.drawEllipse(QRectF(x, track.top() + 3, knob, knob));
    if (hasFocus()) {
        painter.setOpacity(1.0);
        painter.setPen(QPen(m_roles.onSurface, 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), radius + 2, radius + 2);
    }
}

/// Creates the area.
BoundedScroll::BoundedScroll(QWidget *content, int maximum, QWidget *parent) : QScrollArea(parent), m_maximum(maximum)
{
    setFocusPolicy(Qt::NoFocus);
    setFrameShape(QFrame::NoFrame);
    setWidget(content);
    setWidgetResizable(true);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    content->installEventFilter(this);
}

/// Follows the content.
QSize BoundedScroll::sizeHint() const
{
    return {QScrollArea::sizeHint().width(), std::min(contentHeight(), m_maximum)};
}

/// Lets the card be cut to a low output.
QSize BoundedScroll::minimumSizeHint() const
{
    return {0, std::min(contentHeight(), ui::rem(6))};
}

/// Asks for a new height when the content changed.
bool BoundedScroll::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == widget() && event->type() == QEvent::LayoutRequest)
        updateGeometry();
    return QScrollArea::eventFilter(watched, event);
}

/// The size hint of the content alone assumes a width of its own.
int BoundedScroll::contentHeight() const
{
    return widget()->hasHeightForWidth() ? widget()->heightForWidth(viewport()->width()) : widget()->sizeHint().height();
}

/// Asks for a new height after a change of width.
void BoundedScroll::resizeEvent(QResizeEvent *event)
{
    QScrollArea::resizeEvent(event);
    if (event->size().width() != event->oldSize().width())
        updateGeometry();
}

/// Lays out the icon, the texts and the controls.
DeviceRow::DeviceRow(const ui::Roles &roles, bool removable, QWidget *parent) : QWidget(parent), m_roles(roles)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, ui::rem(0.15), 0, ui::rem(0.15));
    outer->setSpacing(ui::rem(0.2));
    auto *line = new QHBoxLayout;
    line->setSpacing(ui::rem(0.6));
    outer->addLayout(line);

    m_icon = new QLabel(this);
    m_icon->setFixedSize(ui::rem(1.4), ui::rem(1.4));
    line->addWidget(m_icon);

    auto *texts = new QVBoxLayout;
    texts->setSpacing(0);
    m_name = new WrapLabel(this);
    texts->addWidget(m_name);
    auto *state = new QHBoxLayout;
    state->setSpacing(ui::rem(0.3));
    m_state = plain(QStringLiteral("muted"), this);
    m_batteryIcon = new QLabel(this);
    m_battery = plain(QStringLiteral("muted"), this);
    state->addWidget(m_state);
    state->addWidget(m_batteryIcon);
    state->addWidget(m_battery);
    state->addStretch(1);
    texts->addLayout(state);
    line->addLayout(texts, 1);

    m_action = new QPushButton(this);
    m_action->setFocusPolicy(Qt::TabFocus);
    // Narrow sides leave more of the row to the name.
    m_action->setStyleSheet(QStringLiteral("QPushButton { padding-left: 8px; padding-right: 8px; }"));
    line->addWidget(m_action);
    connect(m_action, &QPushButton::clicked, this, &DeviceRow::activated);
    if (removable) {
        // Quiet until used: only an icon.
        m_remove = new QToolButton(this);
        m_remove->setIcon(ui::glyphIcon(QStringLiteral("Delete"), roles.onSurfaceVariant, ui::rem(1.15)));
        m_remove->setFocusPolicy(Qt::TabFocus);
        line->addWidget(m_remove);
        connect(m_remove, &QToolButton::clicked, this, &DeviceRow::removeRequested);
    }

    m_error = new WrapLabel(this);
    m_error->setProperty("textRole", QStringLiteral("error"));
    m_error->setStyleSheet(QStringLiteral("color: %1;").arg(roles.dark ? "#fb4934" : "#9d0006"));
    m_error->hide();
    outer->addWidget(m_error);
}

/// Fills the row.
void DeviceRow::present(const Device &device, const QString &state, const QString &error, const QString &action, bool busy)
{
    const QString glyph = glyphName(device.kind);
    if (glyph != m_glyph) {
        m_glyph = glyph;
        setGlyph(m_icon, glyph, m_roles.onSurface, ui::rem(1.4));
    }
    m_name->setContent(device.name);
    m_name->setToolTip(device.name.toHtmlEscaped());
    m_name->setAccessibleName(device.name);
    m_state->setText(state);
    m_state->setVisible(!state.isEmpty());
    const bool battery = device.connected && device.battery >= 0;
    if (battery) {
        setGlyph(m_batteryIcon, QStringLiteral("Battery"), m_roles.onSurfaceVariant, ui::rem(1));
        m_battery->setText(QStringLiteral("%1%").arg(device.battery));
        m_battery->setAccessibleName(QCoreApplication::translate("bt::Page", "Battery %1%").arg(device.battery));
    }
    m_batteryIcon->setVisible(battery);
    m_battery->setVisible(battery);
    m_error->setContent(error);
    m_error->setVisible(!error.isEmpty());
    m_action->setText(action);
    m_action->setEnabled(!busy);
    m_action->setAccessibleName(QStringLiteral("%1: %2").arg(action, device.name));
    if (m_remove) {
        const QString name = QCoreApplication::translate("bt::Page", "Remove %1").arg(device.name);
        m_remove->setToolTip(name.toHtmlEscaped());
        m_remove->setAccessibleName(name);
        m_remove->setEnabled(!busy);
    }
}

/// Creates the card.
DeviceList::DeviceList(const QString &title, QWidget *parent) : QFrame(parent)
{
    setProperty("section", true);
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(ui::rem(0.8), ui::rem(0.5), ui::rem(0.6), ui::rem(0.5));
    m_layout->setSpacing(ui::rem(0.35));
    auto *label = new QLabel(title, this);
    label->setProperty("textRole", "muted");
    m_layout->addWidget(label);
    hide();
}

/// Keeps rows by path and puts them in the given order.
void DeviceList::setDevices(const QList<Device> &devices, const std::function<DeviceRow *(const QString &)> &create,
                            const std::function<void(DeviceRow &, const Device &)> &update)
{
    QStringList paths;
    for (const Device &device : devices)
        paths.append(device.path);
    for (auto it = m_rows.begin(); it != m_rows.end();) {
        if (paths.contains(it.key())) {
            ++it;
            continue;
        }
        it.value()->hide();
        m_layout->removeWidget(it.value());
        // The row may be the one whose button asked for this change.
        it.value()->deleteLater();
        it = m_rows.erase(it);
    }
    for (qsizetype i = 0; i < devices.size(); ++i) {
        const Device &device = devices[i];
        DeviceRow *&row = m_rows[device.path];
        const bool added = !row;
        if (added)
            row = create(device.path);
        // The caption is the first item of the layout.
        const int place = static_cast<int>(i) + 1;
        if (m_layout->indexOf(row) != place)
            m_layout->insertWidget(place, row);
        update(*row, device);
        if (added)
            row->show();
    }
    setVisible(!devices.isEmpty());
}

}  // namespace bt
