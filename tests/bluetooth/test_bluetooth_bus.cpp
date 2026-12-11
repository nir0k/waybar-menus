#include "fake_bluez.h"
#include "modules/bluetooth/agent.h"
#include "modules/bluetooth/page.h"
#include "modules/bluetooth/rfkill.h"
#include "modules/bluetooth/widgets.h"

#include <QApplication>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

#include <memory>

using namespace bt;

namespace {

const QString kHeadphones = QStringLiteral("Aurora Headphones");

/// One test's world: a fake service, the client, the switches and the popup page.
struct World {
    QTemporaryDir dir;
    QDBusConnection server;
    QDBusConnection application;
    std::unique_ptr<FakeBluez> fake;
    std::unique_ptr<Rfkill> rfkill;
    std::unique_ptr<Client> client;
    std::unique_ptr<Page> page;
    QString headphones;
    QString mouse;

    /// Connects both sides to the private bus.
    World(const QString &address, int number)
        : server(QDBusConnection::connectToBus(address, QStringLiteral("server%1").arg(number))),
          application(QDBusConnection::connectToBus(address, QStringLiteral("application%1").arg(number)))
    {
        fake = std::make_unique<FakeBluez>(server);
        fake->createRfkill(dir.path());
        qputenv("WAYBAR_MENUS_RFKILL_DEVICE", dir.filePath("device").toLocal8Bit());
        qputenv("WAYBAR_MENUS_RFKILL_SYSFS", dir.filePath("sysfs").toLocal8Bit());
        rfkill = std::make_unique<Rfkill>();
        rfkill->watch();
    }

    /// Drops both connections, so the next test starts clean.
    ~World()
    {
        page.reset();
        client.reset();
        rfkill.reset();
        fake->stop();
        fake.reset();
        QDBusConnection::disconnectFromBus(server.name());
        QDBusConnection::disconnectFromBus(application.name());
    }

    /// Starts the service with an adapter and two paired devices, then the client and the page.
    void open()
    {
        QVERIFY(fake->start());
        fake->addAdapter(true);
        headphones = fake->addDevice({"AA:00:00:00:00:01", kHeadphones, "audio-headset", 0x240418, true, true, 78});
        mouse = fake->addDevice({"AA:00:00:00:00:05", "Travel Mouse", "input-mouse", 0x580, true, false, -1});
        client = std::make_unique<Client>(application);
        client->waitUntilReady(3000);
        QVERIFY(client->isReady());
        QTRY_COMPARE(client->snapshot().devices.size(), 2);
        page = std::make_unique<Page>(*client, *rfkill, ui::roles({}));
        page->show();
    }

    /// Returns the shown button with the accessible name, or the text of one without a name.
    template <typename Button>
    Button *button(const QString &name) const
    {
        for (Button *candidate : page->findChildren<Button *>()) {
            if ((candidate->accessibleName() == name || (candidate->accessibleName().isEmpty() && candidate->text() == name)) && candidate->isVisibleTo(page.get())
                && candidate->isEnabled())
                return candidate;
        }
        return nullptr;
    }

    /// Whether some shown label contains the text.
    bool shows(const QString &text) const
    {
        for (const QLabel *label : page->findChildren<QLabel *>()) {
            if (label->isVisibleTo(page.get()) && label->text().contains(text))
                return true;
        }
        return false;
    }

    /// Whether a call starting with the text arrived.
    bool called(const QString &start) const
    {
        for (const QString &call : fake->calls) {
            if (call.startsWith(start))
                return true;
        }
        return false;
    }

    /// Returns the object path argument of agent calls.
    static QVariant path(const QString &device) { return QVariant::fromValue(QDBusObjectPath(device)); }
};

}  // namespace

/// The client, the pairing and the page against a fake service on a private bus. The real system
/// bus and radio are never touched: the bus is given to the client and rfkill is redirected.
class BluetoothBusTest : public QObject {
    Q_OBJECT

private slots:
    /// Reads the private bus, which dbus-run-session names.
    void initTestCase()
    {
        m_address = qEnvironmentVariable("DBUS_SESSION_BUS_ADDRESS");
        QVERIFY2(!m_address.isEmpty(), "run under dbus-run-session");
        QVERIFY(m_home.isValid());
        qputenv("XDG_CONFIG_HOME", m_home.filePath("config").toLocal8Bit());
        qputenv("XDG_DATA_HOME", m_home.filePath("data").toLocal8Bit());
    }

    /// A fresh world for each test.
    void init() { m_world = std::make_unique<World>(m_address, ++m_number); }
    /// Removes it.
    void cleanup() { m_world.reset(); }

    /// The module picks the service up when it appears and notices when it goes.
    void serviceAndAdapterComeAndGo()
    {
        World &w = *m_world;
        w.client = std::make_unique<Client>(w.application);
        w.client->waitUntilReady(3000);
        QVERIFY(w.client->isReady());
        QVERIFY(!w.client->snapshot().service);

        QVERIFY(w.fake->start());
        QTRY_VERIFY(w.client->snapshot().service);
        QVERIFY(w.client->snapshot().adapter.path.isEmpty());
        w.fake->addAdapter(true);
        const QString device = w.fake->addDevice({"AA:00:00:00:00:01", kHeadphones, "audio-headset", 0x240418, true, false, -1});
        QTRY_COMPARE(w.client->snapshot().devices.size(), 1);
        QCOMPARE(w.client->snapshot().devices.first().kind, Kind::Headphones);

        w.fake->change(device, kDeviceInterface, "Connected", true);
        QTRY_COMPARE(barState(w.client->snapshot(), {}), BarState::Connected);
        w.fake->removeObject(device);
        QTRY_COMPARE(barState(w.client->snapshot(), {}), BarState::On);
        w.fake->removeAdapter();
        QTRY_VERIFY(w.client->snapshot().adapter.path.isEmpty());
        w.fake->stop();
        QTRY_VERIFY(!w.client->snapshot().service);
        QVERIFY(w.fake->start());
        QTRY_VERIFY(w.client->snapshot().service);
    }

    /// Connect and disconnect from the rows, with a readable error under the device.
    void connectAndDisconnect()
    {
        World &w = *m_world;
        w.open();
        QTRY_VERIFY(w.shows("78%"));

        QTest::mouseClick(w.button<QPushButton>("Connect: Travel Mouse"), Qt::LeftButton);
        QTRY_VERIFY(w.button<QPushButton>("Disconnect: Travel Mouse"));
        QVERIFY(w.called("Connect " + w.mouse));
        QTest::mouseClick(w.button<QPushButton>("Disconnect: Travel Mouse"), Qt::LeftButton);
        QTRY_VERIFY(w.button<QPushButton>("Connect: Travel Mouse"));

        w.fake->failNext("Connect", "org.bluez.Error.ConnectionAttemptFailed");
        QTest::mouseClick(w.button<QPushButton>("Connect: Travel Mouse"), Qt::LeftButton);
        QTRY_VERIFY(w.shows("does not answer"));
        QVERIFY(w.shows("Could not connect “Travel Mouse”"));
        QVERIFY(w.button<QPushButton>("Connect: Travel Mouse"));
    }

    /// Removing asks first, naming the device, and keeps the question after a refusal.
    void removeNeedsConfirmation()
    {
        World &w = *m_world;
        w.open();
        QTest::mouseClick(w.button<QToolButton>("Remove Travel Mouse"), Qt::LeftButton);
        QVERIFY(w.shows("Remove “Travel Mouse”?"));
        QTest::keyClick(w.page->window()->focusWidget(), Qt::Key_Return);  // Cancel has the focus
        QVERIFY(!w.called("RemoveDevice"));
        QCOMPARE(w.page->window()->focusWidget(), w.button<QToolButton>("Remove Travel Mouse"));

        QTest::mouseClick(w.button<QToolButton>("Remove Travel Mouse"), Qt::LeftButton);
        QVERIFY(w.page->handleEscape());
        QVERIFY(!w.page->handleEscape());

        w.fake->failNext("RemoveDevice", "org.bluez.Error.Failed");
        QTest::mouseClick(w.button<QToolButton>("Remove Travel Mouse"), Qt::LeftButton);
        QTest::mouseClick(w.button<QPushButton>("Remove"), Qt::LeftButton);
        QTRY_VERIFY(w.shows("The operation failed."));
        QVERIFY(w.fake->has(w.mouse));
        QTest::mouseClick(w.button<QPushButton>("Remove"), Qt::LeftButton);
        QTRY_VERIFY(!w.fake->has(w.mouse));
        QTRY_VERIFY(w.shows(kHeadphones) || w.button<QPushButton>("Add device"));
        QVERIFY(!w.button<QToolButton>("Remove Travel Mouse"));
    }

    /// Long names and notices are shown whole, however many lines they need.
    void longTextsAreNotCutOff()
    {
        World &w = *m_world;
        w.open();
        const QString name = QStringLiteral("Paired device with a very long name number 14 ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
        w.page->resize(360, 600);
        w.fake->addDevice({"AA:00:00:00:00:09", name, "", 0, true, false, -1});
        w.fake->setBlock(false, false);
        const auto whole = [&] {
            int wrapped = 0;
            for (const WrapLabel *label : w.page->findChildren<WrapLabel *>()) {
                if (!label->isVisibleTo(w.page.get()) || label->text().isEmpty())
                    continue;
                if (label->height() < label->heightForWidth(label->width()))
                    return false;
                wrapped += label->height() >= 2 * label->fontMetrics().height();
            }
            return wrapped > 0;
        };
        QTRY_VERIFY(w.button<QToolButton>("Remove " + name));
        w.page->resize(360, w.page->heightForWidth(360));
        QTRY_VERIFY(whole());
        w.fake->setBlock(false, true);
        QTRY_VERIFY(w.shows("hardware switch"));
        w.page->resize(360, w.page->heightForWidth(360));
        QTRY_VERIFY(whole());
    }

    /// Discovery, visibility and the agent last as long as the add view.
    void addViewRestoresTheAdapter()
    {
        World &w = *m_world;
        w.open();
        w.fake->hide({"BB:00:00:00:00:01", "Arcade Pad", "input-gaming", 0x508, false, false, -1});
        w.fake->hide({"BB:00:00:00:00:06", "", "", 0, false, false, -1});
        QVERIFY(w.fake->agentPath.isEmpty());

        QTest::mouseClick(w.button<QPushButton>("Add device"), Qt::LeftButton);
        QTRY_VERIFY(w.fake->adapter("Discoverable").toBool() && w.fake->adapter("Pairable").toBool()
                    && w.fake->adapter("Discovering").toBool());
        QTRY_VERIFY(w.fake->defaultAgent);
        QCOMPARE(w.fake->capability, "KeyboardDisplay");
        QTRY_VERIFY(w.button<QPushButton>("Pair: Arcade Pad"));
        QCOMPARE(w.page->findChildren<DeviceRow *>().size(), 3);  // two paired, one named find

        QVERIFY(w.page->handleEscape());
        QTRY_VERIFY(!w.fake->adapter("Discoverable").toBool() && !w.fake->adapter("Pairable").toBool()
                    && !w.fake->adapter("Discovering").toBool());
        QTRY_VERIFY(w.fake->agentPath.isEmpty());

        // Leaving and returning before the answers arrive must not take the own values for the previous ones.
        QTest::mouseClick(w.button<QPushButton>("Add device"), Qt::LeftButton);
        QTest::mouseClick(w.button<QToolButton>("Back"), Qt::LeftButton);
        QTest::mouseClick(w.button<QPushButton>("Add device"), Qt::LeftButton);
        // Closing the popup restores before the process ends.
        w.page->shutdown();
        QVERIFY(!w.fake->adapter("Discoverable").toBool());
        QVERIFY(!w.fake->adapter("Pairable").toBool());
        QVERIFY(!w.fake->adapter("Discovering").toBool());
        QVERIFY(w.fake->agentPath.isEmpty());
    }

    /// Values that were on before stay on.
    void addViewKeepsPreviousValues()
    {
        World &w = *m_world;
        w.open();
        w.fake->change(FakeBluez::kAdapter, kAdapterInterface, "Pairable", true);
        w.fake->change(FakeBluez::kAdapter, kAdapterInterface, "Discoverable", true);
        QTRY_VERIFY(w.client->snapshot().adapter.discoverable && w.client->snapshot().adapter.pairable);
        QTest::mouseClick(w.button<QPushButton>("Add device"), Qt::LeftButton);
        w.page->shutdown();
        QVERIFY(w.fake->adapter("Discoverable").toBool());
        QVERIFY(w.fake->adapter("Pairable").toBool());
    }

    /// The add view closes when the adapter or the service goes away.
    void addViewEndsWithTheAdapter()
    {
        World &w = *m_world;
        w.open();
        QTest::mouseClick(w.button<QPushButton>("Add device"), Qt::LeftButton);
        QTRY_VERIFY(w.fake->defaultAgent);
        w.fake->change(FakeBluez::kAdapter, kAdapterInterface, "Powered", false);
        QTRY_VERIFY(w.fake->agentPath.isEmpty());
        QVERIFY(!w.button<QPushButton>("Add device"));

        w.fake->change(FakeBluez::kAdapter, kAdapterInterface, "Powered", true);
        QTRY_VERIFY(w.button<QPushButton>("Add device"));
        QTest::mouseClick(w.button<QPushButton>("Add device"), Qt::LeftButton);
        w.fake->stop();
        QTRY_VERIFY(w.shows("service is not running"));
        QVERIFY(!w.page->holdsOutsideClick());
    }

    /// Pairing trusts, then connects, and returns to the main view.
    void pairTrustConnect()
    {
        World &w = *m_world;
        w.open();
        w.fake->hide({"BB:00:00:00:00:01", "Arcade Pad", "input-gaming", 0x508, false, false, -1});
        QTest::mouseClick(w.button<QPushButton>("Add device"), Qt::LeftButton);
        QTRY_VERIFY(w.button<QPushButton>("Pair: Arcade Pad"));
        w.fake->calls.clear();
        QTest::mouseClick(w.button<QPushButton>("Pair: Arcade Pad"), Qt::LeftButton);
        QTRY_VERIFY(w.button<QPushButton>("Disconnect: Arcade Pad"));
        const QString pad = FakeBluez::kAdapter + "/dev_BB_00_00_00_00_01";
        const qsizetype pair = w.fake->calls.indexOf("Pair " + pad);
        const qsizetype trust = w.fake->calls.indexOf("Set " + pad + " Trusted=true");
        const qsizetype connected = w.fake->calls.indexOf("Connect " + pad);
        QVERIFY(pair >= 0 && trust > pair && connected > trust);
        QTRY_VERIFY(!w.fake->adapter("Discovering").toBool());
    }

    /// A pairing holds the popup; Escape cancels it, and so does closing.
    void pairingCanBeCancelled()
    {
        World &w = *m_world;
        w.open();
        w.fake->hide({"BB:00:00:00:00:05", "Garden Sensor", "", 0, false, false, -1}, FakeBluez::Pairing::Hold);
        QTest::mouseClick(w.button<QPushButton>("Add device"), Qt::LeftButton);
        QTRY_VERIFY(w.button<QPushButton>("Pair: Garden Sensor"));
        QVERIFY(!w.page->holdsOutsideClick());
        QTest::mouseClick(w.button<QPushButton>("Pair: Garden Sensor"), Qt::LeftButton);
        QVERIFY(w.page->holdsOutsideClick());
        QTRY_VERIFY(w.called("Pair "));
        QVERIFY(w.page->handleEscape());
        QTRY_VERIFY(w.called("CancelPairing "));
        QVERIFY(!w.page->holdsOutsideClick());
        QVERIFY(w.button<QPushButton>("Pair: Garden Sensor"));

        w.fake->calls.clear();
        QTest::mouseClick(w.button<QPushButton>("Pair: Garden Sensor"), Qt::LeftButton);
        QTRY_VERIFY(w.called("Pair "));
        w.page->shutdown();
        QVERIFY(w.called("CancelPairing "));
        QVERIFY(!w.fake->adapter("Discoverable").toBool());
    }

    /// A refused pairing stays in the add view with the reason.
    void pairingFailureIsShown()
    {
        World &w = *m_world;
        w.open();
        w.fake->hide({"BB:00:00:00:00:02", "Workshop Laptop", "computer", 0x10c, false, false, -1}, FakeBluez::Pairing::Confirm);
        QTest::mouseClick(w.button<QPushButton>("Add device"), Qt::LeftButton);
        QTRY_VERIFY(w.button<QPushButton>("Pair: Workshop Laptop"));
        QTest::mouseClick(w.button<QPushButton>("Pair: Workshop Laptop"), Qt::LeftButton);
        QTRY_VERIFY(w.shows("042137"));
        QTest::mouseClick(w.button<QPushButton>("Cancel"), Qt::LeftButton);
        QTRY_VERIFY(w.called("CancelPairing "));

        QTest::mouseClick(w.button<QPushButton>("Pair: Workshop Laptop"), Qt::LeftButton);
        QTRY_VERIFY(w.shows("042137"));
        w.fake->finishPair("org.bluez.Error.AuthenticationFailed");
        QTRY_VERIFY(w.shows("codes did not match"));
        QVERIFY(w.shows("Could not pair with “Workshop Laptop”"));
        // The old failure does not stay above a request of another device.
        auto request = w.fake->callAgent("RequestAuthorization", {World::path(w.mouse)});
        QTRY_VERIFY(w.shows("wants to pair"));
        QVERIFY(!w.shows("codes did not match"));
        QTest::mouseClick(w.button<QPushButton>("Reject"), Qt::LeftButton);
        QTRY_VERIFY(request.isFinished());
        QVERIFY(w.button<QPushButton>("Pair: Workshop Laptop"));
    }

    /// Every method of the agent, its replies, cancellation and who may call it.
    void agentAnswersEveryMethod()
    {
        World &w = *m_world;
        w.open();
        QTest::mouseClick(w.button<QPushButton>("Add device"), Qt::LeftButton);
        QTRY_VERIFY(w.fake->defaultAgent);
        const QString phone = w.fake->addDevice({"CC:00:00:00:00:01", "Neighbour Phone", "phone", 0x20c, false, false, -1});
        QTRY_VERIFY(w.button<QPushButton>("Pair: Neighbour Phone"));
        const QVariant device = World::path(phone);
        const auto rejected = [](const QDBusPendingCall &call) { return call.error().name(); };

        auto pin = w.fake->callAgent("RequestPinCode", {device});
        QTRY_VERIFY(w.page->findChild<QLineEdit *>());
        QVERIFY(w.shows("Neighbour Phone"));
        QVERIFY(w.page->holdsOutsideClick());
        w.page->findChild<QLineEdit *>()->setText("1234");
        QTest::keyClick(w.page->findChild<QLineEdit *>(), Qt::Key_Return);
        QTRY_VERIFY(pin.isFinished());
        QCOMPARE(QDBusPendingReply<QString>(pin).value(), "1234");
        QTRY_VERIFY(!w.page->findChild<QLineEdit *>());

        auto passkey = w.fake->callAgent("RequestPasskey", {device});
        QTRY_VERIFY(w.page->findChild<QLineEdit *>());
        QVERIFY(!w.button<QPushButton>("Pair"));
        w.page->findChild<QLineEdit *>()->setText("abc");
        QVERIFY(!w.button<QPushButton>("Pair"));
        QVERIFY(w.page->holdsOutsideClick());
        w.page->findChild<QLineEdit *>()->setText("000123");
        QTest::mouseClick(w.button<QPushButton>("Pair"), Qt::LeftButton);
        QTRY_VERIFY(passkey.isFinished());
        QCOMPARE(QDBusPendingReply<uint>(passkey).value(), 123u);

        auto shown = w.fake->callAgent("DisplayPinCode", {device, QStringLiteral("8431")});
        QTRY_VERIFY(shown.isFinished() && !shown.isError());
        QTRY_VERIFY(w.shows("8431"));
        auto typed = w.fake->callAgent("DisplayPasskey", {device, 7u, QVariant::fromValue(static_cast<ushort>(2))});
        QTRY_VERIFY(typed.isFinished() && !typed.isError());
        QTRY_VERIFY(w.shows("000007"));
        auto cancel = w.fake->callAgent("Cancel", {});
        QTRY_VERIFY(cancel.isFinished() && !cancel.isError());
        QTRY_VERIFY(!w.page->holdsOutsideClick());

        // The accepted pairing request lets the phone through without asking again.
        auto trusted = w.fake->callAgent("RequestAuthorization", {device});
        QTRY_VERIFY(trusted.isFinished() && !trusted.isError());
        const QVariant other = World::path(w.mouse);
        auto confirm = w.fake->callAgent("RequestConfirmation", {other, 583201u});
        QTRY_VERIFY(w.shows("583201"));
        // Only one question is open at a time.
        auto second = w.fake->callAgent("RequestAuthorization", {other});
        QTRY_VERIFY(second.isFinished());
        QCOMPARE(rejected(second), "org.bluez.Error.Rejected");
        QVERIFY(w.shows("wants to pair"));
        // A stray Enter must refuse a request nobody here asked for.
        QCOMPARE(w.page->window()->focusWidget(), w.button<QPushButton>("Reject"));
        QTest::keyClick(w.page->window()->focusWidget(), Qt::Key_Return);
        QTRY_VERIFY(confirm.isFinished());
        QCOMPARE(rejected(confirm), "org.bluez.Error.Rejected");

        auto service = w.fake->callAgent("AuthorizeService", {other, QStringLiteral("0000110b-0000-1000-8000-00805f9b34fb")});
        QTRY_VERIFY(w.button<QPushButton>("Allow"));
        QTest::mouseClick(w.button<QPushButton>("Reject"), Qt::LeftButton);
        QTRY_VERIFY(service.isFinished() && service.isError());

        auto cancelled = w.fake->callAgent("RequestAuthorization", {other});
        QTRY_VERIFY(w.button<QPushButton>("Reject"));
        w.fake->callAgent("Cancel", {});
        QTRY_VERIFY(cancelled.isFinished());
        QCOMPARE(rejected(cancelled), "org.bluez.Error.Canceled");
        QTRY_VERIFY(!w.button<QPushButton>("Reject"));

        auto released = w.fake->callAgent("RequestAuthorization", {other});
        QTRY_VERIFY(w.button<QPushButton>("Reject"));
        auto release = w.fake->callAgent("Release", {});
        QTRY_VERIFY(release.isFinished() && released.isFinished());
        QTRY_VERIFY(!w.page->holdsOutsideClick());

        // Another program on the bus cannot raise a question.
        QDBusConnection intruder = QDBusConnection::connectToBus(m_address, "intruder");
        auto message = QDBusMessage::createMethodCall(w.application.baseService(), kAgentPath, "org.bluez.Agent1",
                                                      "RequestAuthorization");
        message << other;
        auto spoofed = intruder.asyncCall(message);
        QTRY_VERIFY(spoofed.isFinished());
        QCOMPARE(rejected(spoofed), "org.freedesktop.DBus.Error.AccessDenied");
        QVERIFY(!w.page->holdsOutsideClick());
        QDBusConnection::disconnectFromBus("intruder");

        // An open question is refused when the view is left.
        auto open = w.fake->callAgent("RequestAuthorization", {other});
        QTRY_VERIFY(w.page->holdsOutsideClick());
        w.page->shutdown();
        QTRY_VERIFY(open.isFinished() && open.isError());
    }

    /// A pairing started by a phone is trusted once accepted.
    void incomingPairingIsTrusted()
    {
        World &w = *m_world;
        w.open();
        QTest::mouseClick(w.button<QPushButton>("Add device"), Qt::LeftButton);
        QTRY_VERIFY(w.fake->defaultAgent);
        const QString phone = w.fake->addDevice({"CC:00:00:00:00:01", "Neighbour Phone", "phone", 0x20c, false, false, -1});
        QTRY_VERIFY(w.button<QPushButton>("Pair: Neighbour Phone"));
        auto confirm = w.fake->callAgent("RequestConfirmation", {World::path(phone), 583201u});
        QTRY_VERIFY(w.button<QPushButton>("Pair"));
        QTest::mouseClick(w.button<QPushButton>("Pair"), Qt::LeftButton);
        QTRY_VERIFY(confirm.isFinished() && !confirm.isError());
        auto service = w.fake->callAgent("AuthorizeService", {World::path(phone), QStringLiteral("0000110a")});
        QTRY_VERIFY(service.isFinished() && !service.isError());
        w.fake->change(phone, kDeviceInterface, "Paired", true);
        QTRY_VERIFY(w.fake->device(phone, "Trusted").toBool());
        QVERIFY(!w.called("Connect " + phone));
        QTRY_VERIFY(w.button<QPushButton>("Add device"));
    }

    /// Off blocks the radio and powers the adapter down; on lifts the block and waits for the adapter.
    void powerSwitchBlocksAndUnblocks()
    {
        World &w = *m_world;
        w.open();
        Switch *power = w.page->findChild<Switch *>();
        QVERIFY(power->isChecked());
        QTest::mouseClick(power, Qt::LeftButton);
        QTRY_VERIFY(w.rfkill->block().soft);
        QTRY_VERIFY(!w.fake->adapter("Powered").toBool());
        QTRY_VERIFY(w.shows("stays off after a restart"));
        QVERIFY(!power->isChecked() && power->isEnabled());

        // The adapter needs a moment.
        w.fake->failNext("Set", "org.bluez.Error.Busy", 2);
        QTest::mouseClick(power, Qt::LeftButton);
        QTRY_VERIFY(!w.rfkill->block().soft);
        QTRY_VERIFY_WITH_TIMEOUT(w.fake->adapter("Powered").toBool(), 5000);
        QTRY_VERIFY(w.button<QPushButton>("Add device"));
        QVERIFY(power->isChecked());
    }

    /// A hardware block leaves only a message.
    void hardBlock()
    {
        World &w = *m_world;
        w.open();
        w.fake->setBlock(false, true);
        QTRY_VERIFY(w.shows("hardware switch"));
        QVERIFY(!w.page->findChild<Switch *>()->isEnabled());
        QVERIFY(!w.button<QPushButton>("Add device"));
    }

    /// A radio that disappears while blocked can still be unblocked from the popup.
    void softBlockWithoutAdapter()
    {
        World &w = *m_world;
        w.open();
        w.fake->setBlock(true, false);
        w.fake->removeAdapter();
        QTRY_VERIFY(w.client->snapshot().adapter.path.isEmpty());
        Switch *power = w.page->findChild<Switch *>();
        QTRY_VERIFY(power->isEnabled());
        QTest::mouseClick(power, Qt::LeftButton);
        QTRY_VERIFY(!w.rfkill->block().soft);
        w.fake->addAdapter(false);
        QTRY_VERIFY_WITH_TIMEOUT(w.fake->adapter("Powered").toBool(), 5000);
    }

private:
    QString m_address;
    QTemporaryDir m_home;
    std::unique_ptr<World> m_world;
    int m_number = 0;
};

/// Draws off screen.
int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    BluetoothBusTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_bluetooth_bus.moc"
