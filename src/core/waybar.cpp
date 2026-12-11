#include "core/waybar.h"

#include "core/application.h"
#include "core/settings.h"

#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QTextStream>

namespace waybar {

/// Watches the settings directory, because the settings file is replaced on save.
StatusOutput::StatusOutput(std::function<QJsonObject()> build) : m_build(std::move(build))
{
    QDir().mkpath(settings::configDirectory());
    m_watcher.addPath(settings::configDirectory());
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &StatusOutput::update);
}

/// Starts printing.
void StatusOutput::start()
{
    m_started = true;
    update();
}

/// Prints the state if it changed.
void StatusOutput::update()
{
    if (!m_started)
        return;
    // A changed language applies to the running module.
    core::applyLanguage();
    const QByteArray line = QJsonDocument(m_build()).toJson(QJsonDocument::Compact);
    if (line == m_last)
        return;
    m_last = line;
    QTextStream out(stdout);
    out << QString::fromUtf8(line) << Qt::endl;
    if (out.status() != QTextStream::Ok)
        QCoreApplication::quit();
}

}  // namespace waybar
