#pragma once

#include <QString>

namespace core {

/// Returns a size in the largest binary unit that keeps it at least one, such as "3.4 GiB".
QString bytes(qint64 size);

}  // namespace core
