#pragma once

#include <QByteArray>

namespace clk {

/// Runs one time command: calendar or status local|second. Returns the exit status; 2 means the
/// command is unknown.
int run(int argc, char **argv, const QByteArray &command, const QByteArray &argument);

}  // namespace clk
