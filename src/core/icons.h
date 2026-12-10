#pragma once

#include <QByteArray>
#include <QColor>
#include <QIcon>
#include <QImage>
#include <QString>

namespace ui {

/// Renders a glyph at the given pixel size in the colour. A file of the same name in the user's
/// icon directory replaces the built-in drawing.
QImage glyphImage(const QString &name, const QColor &color, int size);
/// Returns the glyph as an SVG document in the colour with the given natural size, for consumers
/// that rasterise it themselves. Returns an empty array if the glyph cannot be read.
QByteArray glyphSvg(const QString &name, const QColor &color, int size);
/// Returns the glyph as an icon sharp enough for scaled outputs.
QIcon glyphIcon(const QString &name, const QColor &color, int size);

}  // namespace ui
