#pragma once

#include "core/theme.h"
#include "modules/system/stats.h"

#include <QString>

class QLabel;
class QVBoxLayout;
class QWidget;

/// Pieces both popup pages of the module are built from.
namespace sys {

/// Creates a secondary line of text.
QLabel *muted(const QString &text, QWidget *parent);
/// Creates a titled card and returns its layout; `summary` receives the label beside the title.
QVBoxLayout *card(const QString &title, QLabel *&summary, QWidget *parent);
/// Returns the colour of a severity, readable on the surface of dark and light palettes; the
/// primary colour for a normal value.
QColor severityColor(const ui::Roles &roles, Severity severity);
/// Words a value with its severity, so the state does not depend on colour, and returns the
/// colour that goes with it. `space` is set for free space, which is alarming when low.
QColor grade(const ui::Roles &roles, QLabel *label, const QString &text, Severity severity, bool space = false);

}  // namespace sys
