#include "core/icons.h"

#include "core/settings.h"

#include <QDir>
#include <QFile>
#include <QPainter>
#include <QPixmap>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSvgRenderer>

namespace ui {

namespace {

/// Reads a glyph and paints it in the colour. A file of the same name in the user's icon
/// directory replaces the built-in drawing. Returns an empty array if neither can be read.
QByteArray tintedGlyph(const QString &name, const QColor &color)
{
    QFile file(settings::configDirectory() + QStringLiteral("/icons/%1.svg").arg(name));
    if (!file.exists())
        file.setFileName(QStringLiteral(":/icons/%1.svg").arg(name));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QByteArray data = file.readAll();
    data.replace("currentColor", color.name().toLatin1());
    return data;
}

}  // namespace

/// Renders a glyph at the given pixel size in the colour.
QImage glyphImage(const QString &name, const QColor &color, int size)
{
    QImage image(size, size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    const QByteArray data = tintedGlyph(name, color);
    if (data.isEmpty())
        return image;
    QSvgRenderer renderer(data);
    renderer.setAspectRatioMode(Qt::KeepAspectRatio);
    QPainter painter(&image);
    renderer.render(&painter);
    return image;
}

/// Returns the tinted glyph with its root element resized. A drawing without a viewBox keeps its
/// own size, because replacing it would crop the content instead of scaling it.
QByteArray glyphSvg(const QString &name, const QColor &color, int size)
{
    QString data = QString::fromUtf8(tintedGlyph(name, color));
    static const QRegularExpression root(QStringLiteral("<svg\\b[^>]*>"));
    const QRegularExpressionMatch match = root.match(data);
    if (!match.hasMatch() || !match.captured().contains(QStringLiteral("viewBox")))
        return data.toUtf8();
    static const QRegularExpression dimensions(QStringLiteral("\\s(?:width|height)\\s*=\\s*(?:\"[^\"]*\"|'[^']*')"));
    QString tag = match.captured();
    tag.remove(dimensions);
    tag.insert(4, QStringLiteral(" width=\"%1\" height=\"%1\"").arg(size));
    return data.replace(match.capturedStart(), match.capturedLength(), tag).toUtf8();
}

/// Returns the glyph as an icon sharp enough for scaled outputs.
QIcon glyphIcon(const QString &name, const QColor &color, int size)
{
    QPixmap pixmap = QPixmap::fromImage(glyphImage(name, color, size * 2));
    pixmap.setDevicePixelRatio(2);
    return QIcon(pixmap);
}

/// Returns the directory that holds the bar's glyphs.
QString barIconDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/waybar-menus/bar-icons");
}

/// Writes every glyph into every directory.
bool writeBarIcons(const QStringList &names, const QColor &ink, const QStringList &directories, const QString &suffix)
{
    bool ok = true;
    for (const QString &directory : directories) {
        ok = QDir().mkpath(directory) && ok;
        for (const QString &name : names) {
            const QByteArray data = glyphSvg(name, ink, 16);
            QSaveFile file(directory + QStringLiteral("/%1%2.svg").arg(name, suffix));
            ok = !data.isEmpty() && file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit() && ok;
        }
    }
    return ok;
}

}  // namespace ui
