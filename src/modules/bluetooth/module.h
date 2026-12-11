#pragma once

#include <QByteArray>

namespace bt {

/// Runs `waybar-menus bluetooth <command>`. Returns the exit status; 2 means an unknown command.
int run(int argc, char **argv, const QByteArray &command, const QByteArray &argument);

}  // namespace bt
