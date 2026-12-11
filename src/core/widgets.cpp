#include "core/widgets.h"

#include "core/icons.h"

#include <QKeyEvent>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QShortcut>
#include <QTabBar>
#include <QPainter>
#include <QStyle>
#include <QStyleOptionButton>
#include <QStyleOptionComboBox>
#include <QStyledItemDelegate>
#include <QStylePainter>
#include <QWheelEvent>

namespace ui {

/// Creates the group with its caption.
FieldGroup::FieldGroup(const Roles &roles, const QString &caption, QWidget *parent)
    : QWidget(parent), m_roles(roles), m_caption(caption)
{
    setAccessibleName(caption);
    // Half of the caption stands above the border, the other half needs room inside it.
    const int line = QFontMetrics(captionFont()).height();
    setContentsMargins(rem(0.7), line + rem(0.35), rem(0.7), rem(0.65));
}

/// Returns the font of the caption.
QFont FieldGroup::captionFont() const
{
    QFont result = font();
    result.setPixelSize(rem(0.85));
    return result;
}

/// Draws the outline with the gap and the caption in it; what is behind shows through.
void FieldGroup::paintEvent(QPaintEvent *)
{
    const QFontMetrics metrics(captionFont());
    const QRect caption(rem(0.625), 0, metrics.horizontalAdvance(m_caption) + rem(0.5), metrics.height());

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.save();
    painter.setClipRegion(QRegion(rect()).subtracted(caption));
    painter.setPen(QPen(m_roles.outline, 1));
    painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, metrics.height() / 2 + 0.5, -0.5, -0.5), 6, 6);
    painter.restore();

    painter.setFont(captionFont());
    painter.setPen(m_roles.onSurfaceVariant);
    painter.drawText(caption, Qt::AlignCenter, m_caption);
}

/// Creates a drop-down whose width does not follow its longest item.
Dropdown::Dropdown(const Roles &roles, QWidget *parent) : QComboBox(parent), m_roles(roles)
{
    setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    setMinimumContentsLength(8);
    setFocusPolicy(Qt::StrongFocus);
    // The style sheet colours list items only with a styled delegate.
    setItemDelegate(new QStyledItemDelegate(this));
}

/// Draws the control and its chevron, eliding a long current value.
void Dropdown::paintEvent(QPaintEvent *)
{
    QStylePainter painter(this);
    QStyleOptionComboBox option;
    initStyleOption(&option);
    painter.drawComplexControl(QStyle::CC_ComboBox, option);
    const int chevron = rem(0.85);
    const QRect text = rect().adjusted(10, 0, -chevron - 16, 0);
    painter.setPen(isEnabled() ? m_roles.onSurface : m_roles.onSurfaceVariant);
    painter.drawText(text, Qt::AlignLeft | Qt::AlignVCenter,
                     fontMetrics().elidedText(currentText(), Qt::ElideRight, text.width()));
    painter.drawImage(QRect(width() - chevron - 8, (height() - chevron) / 2, chevron, chevron),
                      glyphImage(QStringLiteral("ChevronDown"), m_roles.onSurfaceVariant, chevron * 2));
}

/// Passes the wheel to the parent.
void Dropdown::wheelEvent(QWheelEvent *event)
{
    event->ignore();
}

/// Turns stepping keys into opening the list, so one stray press never changes a port or profile.
void Dropdown::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
    case Qt::Key_Home:
    case Qt::Key_End:
        showPopup();
        return;
    default:
        break;
    }
    // Typing a letter would also select an item.
    if (!event->text().isEmpty() && event->text().at(0).isLetterOrNumber()) {
        event->ignore();
        return;
    }
    QComboBox::keyPressEvent(event);
}

/// Creates the check box.
CheckBox::CheckBox(const Roles &roles, const QString &text, QWidget *parent) : QCheckBox(text, parent), m_roles(roles)
{
    setAccessibleName(text);
}

/// Draws the mark over the indicator, which a disabled box fills with the outline colour.
void CheckBox::paintEvent(QPaintEvent *event)
{
    QCheckBox::paintEvent(event);
    if (!isChecked())
        return;
    QStyleOptionButton option;
    initStyleOption(&option);
    const QRect indicator = style()->subElementRect(QStyle::SE_CheckBoxIndicator, &option, this);
    const int side = std::min(indicator.width(), indicator.height()) - 4;
    QRect mark(0, 0, side, side);
    mark.moveCenter(indicator.center());
    QPainter painter(this);
    painter.drawImage(mark, glyphImage(QStringLiteral("Check"), isEnabled() ? m_roles.onPrimary : m_roles.background, side * 4));
}

/// Creates an empty label.
ElidedLabel::ElidedLabel(QWidget *parent) : QLabel(parent)
{
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
}

/// Sets the full text.
void ElidedLabel::setFullText(const QString &text)
{
    m_text = text;
    setToolTip(text.toHtmlEscaped());
    setAccessibleName(text);
    elide();
}

/// Elides the text to the new width.
void ElidedLabel::resizeEvent(QResizeEvent *event)
{
    QLabel::resizeEvent(event);
    elide();
}

/// Shows as much of the full text as fits.
void ElidedLabel::elide()
{
    setTextFormat(Qt::PlainText);
    setText(fontMetrics().elidedText(m_text, Qt::ElideRight, width()));
}

/// Centres a column in a row.
QWidget *centred(QWidget *column, int width, QWidget *parent)
{
    auto *row = new QWidget(parent);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    column->setMaximumWidth(width);
    layout->addStretch(1);
    layout->addWidget(column, 100);
    layout->addStretch(1);
    return row;
}

/// Adds the usual shortcuts.
void addSectionShortcuts(QWidget *window, const std::function<void(int)> &step)
{
    const std::pair<QKeySequence, int> keys[] = {
        {QKeySequence(Qt::CTRL | Qt::Key_Tab), 1},
        {QKeySequence(Qt::CTRL | Qt::Key_PageDown), 1},
        {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Backtab), -1},
        // Wayland reports the key as Tab or Backtab depending on the layout.
        {QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab), -1},
        {QKeySequence(Qt::CTRL | Qt::Key_PageUp), -1}};
    for (const auto &[sequence, by] : keys) {
        QObject::connect(new QShortcut(sequence, window), &QShortcut::activated, window, [step, by] { step(by); });
    }
}

/// Switches the tabs with the shortcuts of the sections.
void addTabShortcuts(QTabBar *tabs, QWidget *window)
{
    addSectionShortcuts(window, [tabs](int by) {
        tabs->setCurrentIndex((tabs->currentIndex() + by + tabs->count()) % tabs->count());
    });
}

}  // namespace ui
