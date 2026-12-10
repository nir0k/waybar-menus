#include "modules/system/sampler.h"
#include "modules/system/stats.h"

#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

/// Checks the parsing, arithmetic and history of the system module.
class TestSystem : public QObject {
    Q_OBJECT

private slots:
    /// I/O wait is idle time and the share is rounded.
    void cpu()
    {
        const auto before = sys::parseCpuTimes("cpu  100 0 100 700 100 0 0 0 0 0\ncpu0 1 0 1 7 1\nintr 5\n");
        const auto now = sys::parseCpuTimes("cpu  150 0 117 750 117 0 0 0 0 0\ncpu0 2 0 2 7 1\n");
        QCOMPARE(before.size(), 2);
        QCOMPARE(sys::cpuPercent(before[0], now[0]), 50);
        QCOMPARE(sys::cpuPercent(before[1], now[1]), 100);
        QCOMPARE(sys::cpuPercent(now[0], now[0]), 0);
    }

    /// Memory in use is what is not available.
    void memory()
    {
        const sys::Memory m = sys::parseMemory("MemTotal: 1000 kB\nMemAvailable: 255 kB\nCached: 100 kB\nBuffers: 10 kB\n"
                                               "SReclaimable: 5 kB\nSwapTotal: 8 kB\nSwapFree: 6 kB\n");
        QCOMPARE(sys::memoryPercent(m), 75);
        QCOMPARE(m.cache, 115 * 1024);
        QCOMPARE(m.swapTotal - m.swapFree, 2 * 1024);
    }

    /// Filesystems are listed once per device without boot by default.
    void disks()
    {
        const QByteArray mounts = "/dev/n1p7 /home btrfs rw 0 0\n/dev/n1p7 / btrfs rw 0 0\ntmpfs /tmp tmpfs rw 0 0\n"
                                  "/dev/zram0 /z ext4 rw 0 0\n/dev/n1p1 /boot/efi vfat rw 0 0\n/dev/n1p6 /boot xfs rw 0 0\n"
                                  "/dev/sda1 /mnt/My\\040Disk ext4 rw 0 0\n";
        const auto shown = sys::parseMounts(mounts, false);
        QCOMPARE(shown.size(), 2);
        QCOMPARE(shown[0].path, QStringLiteral("/"));
        QCOMPARE(shown[1].path, QStringLiteral("/mnt/My Disk"));
        QCOMPARE(sys::parseMounts(mounts, true).size(), 4);
        QCOMPARE(sys::freePercent(1000, 259), 25);
        QCOMPARE(sys::freePercent(0, 0), -1);
    }

    /// Hidden or absent items leave the bar; one always stays.
    void bar()
    {
        QCOMPARE(sys::barResources(true, true, true, true, true), (QList<QByteArray>{"cpu", "memory", "gpu", "disk"}));
        QCOMPARE(sys::barResources(false, true, false, true, false), (QList<QByteArray>{"disk"}));
        QCOMPARE(sys::barResources(false, true, false, false, false), (QList<QByteArray>{"cpu"}));
    }

    /// The card with the most video memory that reports its load is taken.
    void gpu()
    {
        QTemporaryDir drm;
        const auto write = [&](const QString &name, const QByteArray &content) {
            QDir(drm.path()).mkpath(QFileInfo(name).path());
            QFile file(drm.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(content);
        };
        QCOMPARE(sys::findGpu(drm.path()), QString());
        write("card0/device/gpu_busy_percent", "1\n");
        write("card0/device/mem_info_vram_total", "512\n");
        write("card1/device/gpu_busy_percent", "2\n");
        write("card1/device/mem_info_vram_total", "8192\n");
        write("card2/device/mem_info_vram_total", "99999\n");
        QCOMPARE(sys::findGpu(drm.path()), drm.filePath("card1/device"));
        QCOMPARE(sys::readNumber(drm.filePath("card1/device/gpu_busy_percent")), 2);
        QCOMPARE(sys::readNumber(drm.filePath("missing")), -1);
    }

    /// The die temperature wins over the control value, and absent sensors give empty paths.
    void temperatures()
    {
        QTemporaryDir root;
        const auto write = [&](const QString &name, const QByteArray &content) {
            QDir(root.path()).mkpath(QFileInfo(name).path());
            QFile file(root.filePath(name));
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(content);
        };
        QCOMPARE(sys::findCpuSensor(root.path()), QString());
        write("hwmon0/name", "k10temp\n");
        write("hwmon0/temp1_label", "Tctl\n");
        write("hwmon0/temp1_input", "48875\n");
        QCOMPARE(sys::findCpuSensor(root.path()), root.filePath("hwmon0/temp1_input"));
        write("hwmon0/temp2_label", "Tdie\n");
        write("hwmon0/temp2_input", "38875\n");
        QCOMPARE(sys::findCpuSensor(root.path()), root.filePath("hwmon0/temp2_input"));
        QCOMPARE(sys::readTemperature(sys::findCpuSensor(root.path())), 39);
        QCOMPARE(sys::readTemperature(QString()), -1);

        write("hwmon1/name", "nvme\n");
        write("hwmon1/temp1_input", "33850\n");
        write("hwmon1/device/model", "Some Drive  \n");
        const auto drives = sys::findDrives(root.path());
        QCOMPARE(drives.size(), 1);
        QCOMPARE(drives[0].name, QStringLiteral("Some Drive"));

        write("card/hwmon/hwmon5/temp1_label", "edge\n");
        write("card/hwmon/hwmon5/fan1_input", "0\n");
        const auto gpu = sys::findGpuSensors(root.filePath("card"));
        QCOMPARE(gpu.edge, root.filePath("card/hwmon/hwmon5/temp1_input"));
        QCOMPARE(gpu.fan, root.filePath("card/hwmon/hwmon5/fan1_input"));
        QCOMPARE(gpu.junction, QString());
    }

    /// A process name may contain blanks and brackets.
    void process()
    {
        const auto p = sys::parseProcess("42 (a (b) c) S 1 1 1 0 -1 0 0 0 0 0 7 3 0 0 20 0 1 0 100 5000 25 0\n");
        QCOMPARE(p.pid, 42);
        QCOMPARE(p.name, QStringLiteral("a (b) c"));
        QCOMPARE(p.ticks, 10u);
        QCOMPARE(p.residentPages, 25);
        QCOMPARE(sys::parseProcess("").pid, 0);
        const auto grouped = sys::groupByName({{1, "a", 2, 3}, {2, "b", 1, 1}, {3, "a", 5, 7}});
        QCOMPARE(grouped.size(), 2);
        QCOMPARE(grouped[0].name, QStringLiteral("a ×2"));
        QCOMPARE(grouped[0].ticks, 7u);
        QCOMPARE(grouped[0].residentPages, 10);
    }

    /// Thresholds count when reached, from below for load and from above for free space.
    void thresholds()
    {
        QCOMPARE(sys::loadSeverity(69, 70, 90), sys::Severity::Normal);
        QCOMPARE(sys::loadSeverity(70, 70, 90), sys::Severity::Warning);
        QCOMPARE(sys::loadSeverity(90, 70, 90), sys::Severity::Critical);
        QCOMPARE(sys::spaceSeverity(21, 20, 10), sys::Severity::Normal);
        QCOMPARE(sys::spaceSeverity(20, 20, 10), sys::Severity::Warning);
        QCOMPARE(sys::spaceSeverity(10, 20, 10), sys::Severity::Critical);
        QCOMPARE(sys::spaceSeverity(-1, 20, 10), sys::Severity::Normal);
    }

    /// One sample per interval and a bounded history.
    void history()
    {
        sys::State state;
        sys::addSample(state, 2000, {{0, 0}}, 10);
        QVERIFY(!sys::sampleDue(state, 3999));
        QVERIFY(sys::sampleDue(state, 4000));
        sys::addSample(state, 4000, {{50, 100}}, 11);
        QCOMPARE(state.history.last().cpu, 50);
        for (int i = 3; i < 500; ++i)
            sys::addSample(state, i * 2000, {{50, 100}}, 11);
        QCOMPARE(state.history.size(), sys::kHistory);
    }
};

QTEST_GUILESS_MAIN(TestSystem)
#include "test_system.moc"
