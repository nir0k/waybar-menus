#include "core/volume.h"

#include <QtTest>

using core::Level;

/// Tests of the volume rules shared by the bar, the media keys and the popup.
class VolumeTest : public QObject {
    Q_OBJECT

private slots:
    /// Percentages survive a round trip through PulseAudio values.
    void conversionRoundTrips()
    {
        for (int percent = 0; percent <= 150; ++percent)
            QCOMPARE(core::toPercent(core::fromPercent(percent)), percent);
    }

    /// A reset gives full volume without mute; a muted or amplified stream differs from it.
    void defaultLevelIsFullAndAudible()
    {
        QCOMPARE(core::kDefaultLevel, (Level{100, false}));
        QVERIFY(!(Level{100, true} == core::kDefaultLevel));
        QVERIFY(!(Level{120, false} == core::kDefaultLevel));
    }

    /// Stepping up unmutes and stops at the limit without lowering a louder level.
    void stepUpRespectsLimit()
    {
        QCOMPARE(core::stepUp({40, true}), (Level{45, false}));
        QCOMPARE(core::stepUp({98, false}), (Level{100, false}));
        QCOMPARE(core::stepUp({120, false}), (Level{120, false}));
        QCOMPARE(core::stepUp({0, true}), (Level{5, false}));
    }

    /// Reaching zero mutes the level.
    void stepDownMutesAtZero()
    {
        QCOMPARE(core::stepDown({10, false}), (Level{5, false}));
        QCOMPARE(core::stepDown({3, false}), (Level{0, true}));
        QCOMPARE(core::stepDown({0, false}), (Level{0, true}));
        QCOMPARE(core::stepDown({50, true}), (Level{45, true}));
    }

    /// A slider position is clamped and mutes only at zero.
    void sliderSetsLevel()
    {
        QCOMPARE(core::setPercent(0), (Level{0, true}));
        QCOMPARE(core::setPercent(1), (Level{1, false}));
        QCOMPARE(core::setPercent(130), (Level{100, false}));
    }

    /// Unmuting a silent level makes it audible.
    void toggleRaisesSilentLevel()
    {
        QCOMPARE(core::toggleMute({60, false}), (Level{60, true}));
        QCOMPARE(core::toggleMute({60, true}), (Level{60, false}));
        QCOMPARE(core::toggleMute({0, true}), (Level{5, false}));
    }

    /// Icon strength follows the level and the mute flag.
    void iconStrength()
    {
        QCOMPARE(core::strength({0, false}), core::Strength::Muted);
        QCOMPARE(core::strength({80, true}), core::Strength::Muted);
        QCOMPARE(core::strength({33, false}), core::Strength::Low);
        QCOMPARE(core::strength({34, false}), core::Strength::Medium);
        QCOMPARE(core::strength({67, false}), core::Strength::High);
    }
};

QTEST_APPLESS_MAIN(VolumeTest)
#include "test_volume.moc"
