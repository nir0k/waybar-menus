#include "modules/audio/volume.h"

#include <QtTest>

using audio::Level;

/// Tests of the volume rules shared by the bar, the media keys and the popup.
class VolumeTest : public QObject {
    Q_OBJECT

private slots:
    /// Percentages survive a round trip through PulseAudio values.
    void conversionRoundTrips()
    {
        for (int percent = 0; percent <= 150; ++percent)
            QCOMPARE(audio::toPercent(audio::fromPercent(percent)), percent);
    }

    /// A reset gives full volume without mute; a muted or amplified stream differs from it.
    void defaultLevelIsFullAndAudible()
    {
        QCOMPARE(audio::kDefaultLevel, (Level{100, false}));
        QVERIFY(!(Level{100, true} == audio::kDefaultLevel));
        QVERIFY(!(Level{120, false} == audio::kDefaultLevel));
    }

    /// Stepping up unmutes and stops at the limit without lowering a louder level.
    void stepUpRespectsLimit()
    {
        QCOMPARE(audio::stepUp({40, true}), (Level{45, false}));
        QCOMPARE(audio::stepUp({98, false}), (Level{100, false}));
        QCOMPARE(audio::stepUp({120, false}), (Level{120, false}));
        QCOMPARE(audio::stepUp({0, true}), (Level{5, false}));
    }

    /// Reaching zero mutes the level.
    void stepDownMutesAtZero()
    {
        QCOMPARE(audio::stepDown({10, false}), (Level{5, false}));
        QCOMPARE(audio::stepDown({3, false}), (Level{0, true}));
        QCOMPARE(audio::stepDown({0, false}), (Level{0, true}));
        QCOMPARE(audio::stepDown({50, true}), (Level{45, true}));
    }

    /// A slider position is clamped and mutes only at zero.
    void sliderSetsLevel()
    {
        QCOMPARE(audio::setPercent(0), (Level{0, true}));
        QCOMPARE(audio::setPercent(1), (Level{1, false}));
        QCOMPARE(audio::setPercent(130), (Level{100, false}));
    }

    /// Unmuting a silent level makes it audible.
    void toggleRaisesSilentLevel()
    {
        QCOMPARE(audio::toggleMute({60, false}), (Level{60, true}));
        QCOMPARE(audio::toggleMute({60, true}), (Level{60, false}));
        QCOMPARE(audio::toggleMute({0, true}), (Level{5, false}));
    }

    /// Icon strength follows the level and the mute flag.
    void iconStrength()
    {
        QCOMPARE(audio::strength({0, false}), audio::Strength::Muted);
        QCOMPARE(audio::strength({80, true}), audio::Strength::Muted);
        QCOMPARE(audio::strength({33, false}), audio::Strength::Low);
        QCOMPARE(audio::strength({34, false}), audio::Strength::Medium);
        QCOMPARE(audio::strength({67, false}), audio::Strength::High);
    }
};

QTEST_APPLESS_MAIN(VolumeTest)
#include "test_volume.moc"
