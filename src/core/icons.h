#pragma once

#include <QByteArray>
#include <QColor>
#include <QIcon>
#include <QImage>
#include <QString>
#include <QStringList>

namespace ui {

/// Renders a glyph at the given pixel size in the colour. A file of the same name in the user's
/// icon directory replaces the built-in drawing.
QImage glyphImage(const QString &name, const QColor &color, int size);
/// Returns the glyph as an SVG document in the colour with the given natural size, for consumers
/// that rasterise it themselves. Returns an empty array if the glyph cannot be read.
QByteArray glyphSvg(const QString &name, const QColor &color, int size);
/// Returns the glyph as an icon sharp enough for scaled outputs.
QIcon glyphIcon(const QString &name, const QColor &color, int size);

/// Returns the directory that holds the bar's glyphs.
QString barIconDirectory();
/// Renders glyphs in the ink colour to SVG files that waybar's style sheet refers to, into every
/// directory; `suffix` is added to the file names, for a second colour of the same glyphs.
/// Returns false if any file cannot be written.
bool writeBarIcons(const QStringList &names, const QColor &ink, const QStringList &directories,
                   const QString &suffix = {});

}  // namespace ui
