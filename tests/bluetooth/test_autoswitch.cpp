#include "modules/bluetooth/autoswitch.h"

#include <QTemporaryDir>
#include <QTest>

namespace {

const QStringList kCard{"alsa_card.pci-0", "bluez_card.AA_BB"};
const QStringList kSink{"alsa_output.pci-0.analog", "bluez_output.AA_BB.1"};
// The monitor comes first to show that it is never taken as the microphone.
const QStringList kSource{"bluez_input.AA:BB.monitor", "bluez_input.AA:BB"};

}  // namespace

class TestAutoSwitch : public QObject {
    Q_OBJECT

private slots:
    void init() { m_dir.reset(new QTemporaryDir); }

    /// A connection switches both directions once; later events keep the user's choice.
    void newConnection()
    {
        bt::AutoSwitch tracker(state());
        QVERIFY(tracker.update({"alsa_card.pci-0"}, {}, {}, true, 0).sinks.isEmpty());
        const bt::SwitchPlan plan = tracker.update(kCard, kSink, kSource, true, 10);
        QCOMPARE(plan.sinks, QStringList{"bluez_output.AA_BB.1"});
        QCOMPARE(plan.sources, QStringList{"bluez_input.AA:BB"});
        QVERIFY(isEmpty(tracker.update(kCard, kSink, kSource, true, 20)));
    }

    /// The nodes of a profile change disappear and return while the card stays.
    void profileChange()
    {
        bt::AutoSwitch tracker(state());
        tracker.update(kCard, kSink, kSource, true, 0);
        QVERIFY(isEmpty(tracker.update(kCard, {}, {}, true, 10)));
        QVERIFY(isEmpty(tracker.update(kCard, {"bluez_output.AA_BB.2"}, kSource, true, 20)));
    }

    /// A card that returns after its removal is a new connection, however it was noticed.
    void reconnection()
    {
        bt::AutoSwitch tracker(state());
        tracker.update(kCard, kSink, kSource, true, 0);
        tracker.update({}, {}, {}, true, 10);
        QVERIFY(!isEmpty(tracker.update(kCard, kSink, kSource, true, 20)));
        tracker.forget("bluez_card.AA_BB");
        QVERIFY(!isEmpty(tracker.update(kCard, kSink, kSource, true, 30)));
    }

    /// The handled cards survive the process; one removed in between is a new connection.
    void processRestart()
    {
        bt::AutoSwitch(state()).update(kCard, kSink, kSource, true, 0);
        QVERIFY(isEmpty(bt::AutoSwitch(state()).update(kCard, kSink, kSource, true, 10)));
        bt::AutoSwitch(state()).update({}, {}, {}, true, 20);
        QVERIFY(!isEmpty(bt::AutoSwitch(state()).update(kCard, kSink, kSource, true, 30)));
    }

    /// Switched off, nothing changes, also after it is switched on for the same connection.
    void disabled()
    {
        bt::AutoSwitch tracker(state());
        QVERIFY(isEmpty(tracker.update(kCard, kSink, kSource, false, 0)));
        QVERIFY(isEmpty(tracker.update(kCard, kSink, kSource, true, 10)));
        QVERIFY(isEmpty(bt::AutoSwitch(state()).update(kCard, kSink, kSource, true, 20)));
        tracker.update({}, {}, {}, true, 30);
        QVERIFY(!isEmpty(tracker.update(kCard, kSink, kSource, true, 40)));
    }

    /// Switching off drops what was still being waited for.
    void disabledWhileWaiting()
    {
        bt::AutoSwitch tracker(state());
        tracker.update(kCard, {}, {}, true, 0);
        tracker.update(kCard, {}, {}, false, 10);
        QVERIFY(isEmpty(tracker.update(kCard, kSink, kSource, true, 20)));
    }

    /// Output and input are applied separately when they appear, within the limit only.
    void lateNodes()
    {
        bt::AutoSwitch tracker(state());
        QVERIFY(isEmpty(tracker.update(kCard, {}, {}, true, 0)));
        const bt::SwitchPlan first = tracker.update(kCard, kSink, {}, true, 5000);
        QCOMPARE(first.sinks.size(), 1);
        QVERIFY(first.sources.isEmpty());
        const bt::SwitchPlan second = tracker.update(kCard, kSink, kSource, true, bt::AutoSwitch::kWaitLimitMs);
        QVERIFY(second.sinks.isEmpty());
        QCOMPARE(second.sources.size(), 1);

        tracker.forget("bluez_card.AA_BB");
        tracker.update(kCard, {}, {}, true, 100000);
        QVERIFY(isEmpty(tracker.update(kCard, kSink, kSource, true, 100001 + bt::AutoSwitch::kWaitLimitMs)));
    }

private:
    /// Returns the state file of the current test.
    QString state() const { return m_dir->filePath("cards"); }
    /// Reports that no default is to be changed.
    static bool isEmpty(const bt::SwitchPlan &plan) { return plan.sinks.isEmpty() && plan.sources.isEmpty(); }

    std::unique_ptr<QTemporaryDir> m_dir;
};

QTEST_GUILESS_MAIN(TestAutoSwitch)
#include "test_autoswitch.moc"
