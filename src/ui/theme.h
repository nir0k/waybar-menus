#pragma once

#include "settings/settings.h"
#include "ui/palettes_generated.h"

#include <QColor>

class QApplication;

namespace ui {

/// Colour roles of a palette variant used by the popup.
struct Roles {
    bool dark;
    QColor primary, onPrimary, primaryContainer, background, surface, raised, outline, outlineVariant,
        onSurface, onSurfaceVariant;
};

/// Returns the palette with the id; an unknown id gives the default palette.
const Palette &palette(const QString &id);
/// Resolves the palette and the mode against the desktop's colour scheme and returns the roles.
/// A palette with one variant uses it in every mode.
Roles roles(const settings::Preferences &preferences);
/// Applies the font size, palette and style sheet generated from the roles to the application.
void applyTheme(QApplication &app, const Roles &roles);
/// Returns the size of one rem in pixels.
int rem(double factor = 1.0);

}  // namespace ui
