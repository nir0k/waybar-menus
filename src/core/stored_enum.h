#pragma once

#include <QSettings>
#include <QStringList>

namespace settings {

/// Reads one enumerated value stored by name; unknown names give the first enumerator.
template <typename Enum>
Enum readEnum(const QSettings &file, const char *key, const QStringList &names)
{
    return static_cast<Enum>(qMax(0, names.indexOf(file.value(QLatin1String(key)).toString())));
}

}  // namespace settings
