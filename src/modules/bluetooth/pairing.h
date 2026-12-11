#pragma once

#include "modules/bluetooth/agent.h"

#include <QSet>

namespace bt {

/// Everything that is on only while the reader adds a device: discovery, visibility, the agent
/// and one pairing at a time. stop() restores what the adapter had before.
class Pairing : public QObject {
    Q_OBJECT

public:
    /// What happens to the chosen device.
    enum class Stage { Idle, Pairing, Connecting };

    /// Does nothing until start().
    explicit Pairing(Client &client, QObject *parent = nullptr);

    /// Makes the adapter pairable and visible, searches and registers the agent.
    void start();
    /// Cancels a pairing, stops searching, restores the adapter and unregisters the agent.
    void stop();
    /// Stops and waits for bluetoothd to answer, for at most `milliseconds`; for leaving the process.
    void shutdown(int milliseconds = 1500);
    /// Whether start() is in effect.
    bool isActive() const { return m_active; }

    /// Pairs, trusts and connects a discovered device.
    void pair(const QString &device);
    /// Gives up the pairing or connection in progress.
    void cancel();

    /// Answers the open question of the agent. A device whose own pairing request is accepted is
    /// trusted once it is paired. Returns false for an input that cannot be sent.
    bool accept(const QString &input = {});

    /// Refuses the open question, or drops a shown code, without touching a pairing.
    void refuse();

    /// Returns the stage of the chosen device.
    Stage stage() const { return m_stage; }
    /// Returns the object path of the chosen device.
    QString device() const { return m_device; }
    /// Returns why the last pairing failed.
    QString error() const { return m_error; }
    /// Returns the agent, which holds the open question.
    Agent &agent() { return m_agent; }
    /// Returns the open question.
    const Prompt &prompt() const { return m_agent.prompt(); }

signals:
    /// Stage, error or question changed.
    void changed();
    /// A device has been paired; `error` says why it is not connected, if it is not.
    void finished(const QString &device, const QString &error);

private:
    /// Calls a method or sets a property while leaving, and counts the answer.
    Reply counted();
    /// Trusts the paired device and connects it.
    void connectDevice(quint64 attempt);
    /// Trusts a device whose own pairing request was accepted once it is paired.
    void followIncoming();

    Client &m_client;
    Agent m_agent;
    Stage m_stage = Stage::Idle;
    QString m_adapter;
    QString m_device;
    QString m_error;
    /// Name of the chosen device, for its error.
    QString m_name;
    /// Devices whose pairing request the reader accepted.
    QSet<QString> m_incoming;
    bool m_active = false;
    /// Whether this view turned the property on and has to turn it off again.
    bool m_discoverableSet = false;
    bool m_pairableSet = false;
    /// Whether turning it off has been asked and not yet answered.
    bool m_discoverableRestoring = false;
    bool m_pairableRestoring = false;
    /// Tells the answers of an abandoned attempt apart.
    quint64 m_attempt = 0;
    /// Calls of stop() that bluetoothd has not answered.
    int m_leaving = 0;
};

}  // namespace bt
