#pragma once

#include "core/volume.h"

#include <QByteArray>
#include <QColor>
#include <QIcon>
#include <QImage>
#include <QString>

namespace ui {

/// Returns the glyph name of a speaker level.
QString speakerGlyph(core::Level level);
/// Returns the glyph name of a microphone state.
QString microphoneGlyph(core::Level level);
/// Renders a glyph at the given pixel size in the colour. A file of the same name in the user's
/// icon directory replaces the built-in drawing.
QImage glyphImage(const QString &name, const QColor &color, int size);
/// Returns the glyph as an SVG document in the colour with the given natural size, for consumers
/// that rasterise it themselves. Returns an empty array if the glyph cannot be read.
QByteArray glyphSvg(const QString &name, const QColor &color, int size);
/// Returns the glyph as an icon sharp enough for scaled outputs.
QIcon glyphIcon(const QString &name, const QColor &color, int size);

}  // namespace ui
