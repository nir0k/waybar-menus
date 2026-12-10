#pragma once

#include "modules/audio/audio_service.h"
#include "core/widgets.h"
#include "modules/audio/volume_widgets.h"

#include <QPushButton>
#include <QScrollArea>
#include <QWidget>

#include <functional>

class QApplication;
class QStackedWidget;
class QTabBar;
class QVBoxLayout;

namespace popup {
class AppsSection;
}

namespace mixer {

class LevelMeter;

/// The sound settings window with a tab each for outputs, inputs and applications: volume,
/// default, port and card profile of every device, and the volume of every application.
class MixerWindow : public QWidget {
    Q_OBJECT

public:
    /// Builds the window and keeps it in step with the sound server.
    MixerWindow(QApplication &app, audio::AudioService &audio);

protected:
    /// Closes on Escape.
    void keyPressEvent(QKeyEvent *event) override;
    /// Lets the meters record only while the window is on screen.
    bool eventFilter(QObject *watched, QEvent *event) override;
    /// Starts following the window's visibility once it has a native window.
    void showEvent(QShowEvent *event) override;

private:
    /// Widgets of one device.
    struct Row {
        audio::Direction direction;
        quint32 index;
        ui::MuteButton *mute;
        ui::VolumeSlider *slider;
        QLabel *percent;
        QLabel *isDefault;
        QPushButton *makeDefault;
        ui::Dropdown *ports;
        ui::Dropdown *profiles;
        LevelMeter *meter;
    };

    /// Describes everything that decides which widgets exist; values are not part of it.
    QString structure() const;
    /// Updates the values, rebuilding the widgets first if the structure changed.
    void refresh();
    /// Replaces the content of every tab.
    void rebuild();
    /// Replaces the content of one tab and returns its column, keeping the scroll position.
    QVBoxLayout *newPage(int tab);
    /// Adds the block of a device to the layout.
    void addDevice(QVBoxLayout *layout, audio::Direction direction, quint32 index, bool withProfile, quint32 card);
    /// Adds a labelled drop-down of the profiles of a card.
    ui::Dropdown *addProfiles(QVBoxLayout *layout, QWidget *parent, quint32 card);
    /// Starts or stops the meters: they record only while their tab is on screen.
    void updateMeters();

    QApplication &m_app;
    audio::AudioService &m_audio;
    ui::Roles m_roles;
    QTabBar *m_tabs;
    /// Resets the application levels; shown beside the tabs on the applications tab.
    QPushButton *m_reset;
    /// One scroll area per tab.
    QStackedWidget *m_pages;
    popup::AppsSection *m_apps = nullptr;
    QList<Row> m_rows;
    QString m_structure;
    /// Accessible name of the control to focus once rebuilt widgets are filled.
    QString m_focused;
    bool m_rebuild = true;
};

}  // namespace mixer
