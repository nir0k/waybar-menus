#include "modules/system/page_parts.h"

#include <QCoreApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace sys {

/// Marks the label for the muted role of the style sheet.
QLabel *muted(const QString &text, QWidget *parent)
{
    auto *label = new QLabel(text, parent);
    label->setProperty("textRole", "muted");
    return label;
}

/// Creates a card with its title row.
QVBoxLayout *card(const QString &title, QLabel *&summary, QWidget *parent)
{
    auto *frame = new QFrame(parent);
    frame->setProperty("section", true);
    auto *layout = new QVBoxLayout(frame);
    layout->setContentsMargins(ui::rem(0.9), ui::rem(0.6), ui::rem(0.9), ui::rem(0.7));
    layout->setSpacing(ui::rem(0.35));
    auto *top = new QHBoxLayout;
    auto *label = new QLabel(title, frame);
    label->setProperty("textRole", "section");
    summary = new QLabel(frame);
    top->addWidget(label, 1);
    top->addWidget(summary);
    layout->addLayout(top);
    return layout;
}

/// Picks the colour for the surface.
QColor severityColor(const ui::Roles &roles, Severity severity)
{
    if (severity == Severity::Critical)
        return QColor(roles.dark ? 0xfb4934 : 0x9d0006);
    if (severity == Severity::Warning)
        return QColor(roles.dark ? 0xfabd2f : 0x8a5a00);
    return roles.primary;
}

/// Adds the word for a severity.
QColor grade(const ui::Roles &roles, QLabel *label, const QString &text, Severity severity, bool space)
{
    const QColor color = severityColor(roles, severity);
    const QString word = severity == Severity::Critical
                             ? (space ? QCoreApplication::translate("sys::Page", "almost full")
                                      : QCoreApplication::translate("sys::Page", "critical"))
                             : (space ? QCoreApplication::translate("sys::Page", "little space")
                                      : QCoreApplication::translate("sys::Page", "high"));
    label->setText(severity == Severity::Normal ? text : QStringLiteral("%1 · %2").arg(text, word));
    label->setStyleSheet(severity == Severity::Normal ? QString() : QStringLiteral("color: %1;").arg(color.name()));
    return color;
}

}  // namespace sys
