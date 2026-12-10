#include "core/format.h"

#include <QCoreApplication>
#include <QLocale>

namespace core {

/// Returns a size with one decimal from MiB up.
QString bytes(qint64 size)
{
    const char *const units[] = {QT_TRANSLATE_NOOP("core::Format", "B"), QT_TRANSLATE_NOOP("core::Format", "KiB"),
                                 QT_TRANSLATE_NOOP("core::Format", "MiB"), QT_TRANSLATE_NOOP("core::Format", "GiB"),
                                 QT_TRANSLATE_NOOP("core::Format", "TiB")};
    double value = static_cast<double>(qMax<qint64>(0, size));
    int unit = 0;
    while (value >= 1000 && unit < 4) {
        value /= 1024;
        ++unit;
    }
    return QLocale().toString(value, 'f', unit < 2 ? 0 : 1) + QLatin1Char(' ')
           + QCoreApplication::translate("core::Format", units[unit]);
}

}  // namespace core
