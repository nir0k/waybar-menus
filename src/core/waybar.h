#pragma once

#include <QByteArray>
#include <QFileSystemWatcher>
#include <QJsonObject>
#include <QObject>

#include <functional>

namespace waybar {

/// The JSON lines of one custom waybar module on standard output. A line is printed only when
/// it differs from the previous one, and again when the settings change. The application quits
/// when the bar stops reading.
class StatusOutput : public QObject {
    Q_OBJECT

public:
    /// `build` returns the current state of the module.
    explicit StatusOutput(std::function<QJsonObject()> build);
    /// Starts printing; called once the state is known, so the bar never flashes an empty one.
    void start();
    /// Prints the state if it changed.
    void update();

private:
    std::function<QJsonObject()> m_build;
    QFileSystemWatcher m_watcher;
    QByteArray m_last;
    bool m_started = false;
};

}  // namespace waybar
