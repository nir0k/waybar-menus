#include "core/widgets.h"
#include "modules/audio/volume_widgets.h"

#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QTest>

/// Checks when a volume slider reports that an adjustment is finished.
class TestSlider : public QObject {
    Q_OBJECT

private slots:
    /// A click on the track reports once, on release.
    void clickSettlesOnRelease()
    {
        ui::VolumeSlider slider;
        slider.resize(200, 20);
        QSignalSpy settled(&slider, &ui::VolumeSlider::settled);
        QTest::mousePress(&slider, Qt::LeftButton, {}, QPoint(150, 10));
        QCOMPARE(settled.size(), 0);
        QTest::mouseRelease(&slider, Qt::LeftButton, {}, QPoint(150, 10));
        QCOMPARE(settled.size(), 1);
        QTest::qWait(500);
        QCOMPARE(settled.size(), 1);
    }

    /// A run of key presses reports once, after the last one.
    void keysSettleOnce()
    {
        ui::VolumeSlider slider;
        QSignalSpy settled(&slider, &ui::VolumeSlider::settled);
        for (int i = 0; i < 4; ++i) {
            QTest::keyClick(&slider, Qt::Key_Right);
            QTest::qWait(50);
        }
        QCOMPARE(settled.size(), 0);
        QTRY_COMPARE(settled.size(), 1);
        QTest::qWait(500);
        QCOMPARE(settled.size(), 1);
    }

    /// The wheel changes a slider on its own, but scrolls a list that has somewhere to go.
    void wheelScrollsAScrollableList()
    {
        const auto notchDown = [](QWidget *target) {
            QWheelEvent event({5, 5}, target->mapToGlobal(QPointF(5, 5)), {}, {0, -120}, Qt::NoButton, Qt::NoModifier,
                              Qt::NoScrollPhase, false);
            QApplication::sendEvent(target, &event);
            return event.isAccepted();
        };
        ui::VolumeSlider alone;
        alone.showValue(50);
        QVERIFY(notchDown(&alone));
        QCOMPARE(alone.value(), 45);

        QScrollArea area;
        auto *content = new QWidget;
        auto *layout = new QVBoxLayout(content);
        auto *listed = new ui::VolumeSlider;
        layout->addWidget(listed);
        content->setMinimumHeight(600);
        area.setWidget(content);
        area.setWidgetResizable(true);
        area.resize(200, 100);
        area.show();
        QTRY_VERIFY(area.verticalScrollBar()->maximum() > 0);
        listed->showValue(50);
        // Not accepted, so the event goes on to the list.
        QVERIFY(!notchDown(listed));
        QCOMPARE(listed->value(), 50);
    }

    /// A value shown from the sound server is not an adjustment.
    void shownValueIsSilent()
    {
        ui::VolumeSlider slider;
        QSignalSpy settled(&slider, &ui::VolumeSlider::settled);
        slider.showValue(40);
        QTest::qWait(500);
        QCOMPARE(settled.size(), 0);
    }
};

QTEST_MAIN(TestSlider)
#include "test_slider.moc"
