cmake_minimum_required(VERSION 3.28)
project(waybar-menus VERSION 0.10.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Svg DBus Network LinguistTools)
find_package(LayerShellQt 6 REQUIRED)
find_package(KF6PulseAudioQt 1.6 REQUIRED)
find_package(KF6Holidays 6 REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(CANBERRA REQUIRED IMPORTED_TARGET libcanberra)
pkg_check_modules(PULSE REQUIRED IMPORTED_TARGET libpulse)

# Pure volume rules, testable without a session.
add_library(audio-volume STATIC src/modules/audio/volume.cpp)
target_include_directories(audio-volume PUBLIC src)
target_link_libraries(audio-volume PUBLIC Qt6::Core)

# Sources of the shared core; every module builds on them.
set(CORE_SOURCES
    src/core/application.cpp
    src/core/format.cpp
    src/core/icons.cpp
    src/core/notification.cpp
    src/core/popup_page.h
    src/core/popup_window.cpp
    src/core/settings.cpp
    src/core/settings_form.cpp
    src/core/settings_window.cpp
    src/core/theme.cpp
    src/core/waybar.cpp
    src/core/widgets.cpp
)
set(AUDIO_SOURCES
    src/modules/audio/apps_section.cpp
    src/modules/audio/audio_service.cpp
    src/modules/audio/bar_commands.cpp
    src/modules/audio/bar_icons.cpp
    src/modules/audio/feedback.cpp
    src/modules/audio/glyphs.cpp
    src/modules/audio/level_meter.cpp
    src/modules/audio/mixer_window.cpp
    src/modules/audio/module.cpp
    src/modules/audio/notification.cpp
    src/modules/audio/osd.cpp
    src/modules/audio/osd_window.cpp
    src/modules/audio/preferences.cpp
    src/modules/audio/settings_section.cpp
    src/modules/audio/sound_view.cpp
    src/modules/audio/volume_widgets.cpp
)

set(SYSTEM_SOURCES
    src/modules/system/bar.cpp
    src/modules/system/charts.cpp
    src/modules/system/module.cpp
    src/modules/system/page.cpp
    src/modules/system/page_parts.cpp
    src/modules/system/preferences.cpp
    src/modules/system/processes.cpp
    src/modules/system/settings_section.cpp
    src/modules/system/temperature_page.cpp
)
# Parsing, arithmetic and the shared history, testable without a session.
add_library(system-stats STATIC src/modules/system/stats.cpp src/modules/system/sampler.cpp)
target_include_directories(system-stats PUBLIC src)
target_link_libraries(system-stats PUBLIC Qt6::Core)

set(TIME_SOURCES
    src/modules/time/bar.cpp
    src/modules/time/calendar_grid.cpp
    src/modules/time/module.cpp
    src/modules/time/page.cpp
    src/modules/time/preferences.cpp
    src/modules/time/settings_section.cpp
)
# Calendar arithmetic and holidays, testable without a session.
add_library(time-core STATIC src/modules/time/calendar.cpp src/modules/time/holidays.cpp)
target_include_directories(time-core PUBLIC src)
target_link_libraries(time-core PUBLIC Qt6::Core PRIVATE KF6::Holidays)

# The client of BlueZ, the pairing and the popup page, which the tests run against a fake service.
set(BLUETOOTH_SOURCES
    src/modules/bluetooth/agent.cpp
    src/modules/bluetooth/bar.cpp
    src/modules/bluetooth/client.cpp
    src/modules/bluetooth/page.cpp
    src/modules/bluetooth/pairing.cpp
    src/modules/bluetooth/power.cpp
    src/modules/bluetooth/preferences.cpp
    src/modules/bluetooth/rfkill.cpp
    src/modules/bluetooth/state.cpp
    src/modules/bluetooth/widgets.cpp
)
qt_add_executable(waybar-menus src/main.cpp ${CORE_SOURCES} ${AUDIO_SOURCES} ${SYSTEM_SOURCES} ${TIME_SOURCES}
    ${BLUETOOTH_SOURCES} src/modules/bluetooth/module.cpp src/modules/bluetooth/settings_section.cpp
    src/modules/bluetooth/autoswitch.cpp src/modules/bluetooth/autoswitch_service.cpp)
target_compile_options(waybar-menus PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(waybar-menus PRIVATE audio-volume system-stats time-core Qt6::Widgets Qt6::Svg Qt6::DBus Qt6::Network LayerShellQt::Interface KF6::PulseAudioQt PkgConfig::CANBERRA PkgConfig::PULSE)

set(AUDIO_ICONS VolumeMuted VolumeLow VolumeMedium VolumeHigh Microphone MicrophoneMuted Settings ChevronDown ChevronLeft ChevronRight Close Reset Cpu Memory HardDrive GpuCard Temperature Time Check
    Bluetooth BluetoothOff BluetoothConnected Headphones Smartphone Laptop Desktop Keyboard Gamepad Speaker Mouse Battery Add Delete Back)
set(AUDIO_ICON_FILES "")
foreach(name IN LISTS AUDIO_ICONS)
    list(APPEND AUDIO_ICON_FILES icons/${name}.svg)
endforeach()
qt_add_resources(waybar-menus icons PREFIX / FILES ${AUDIO_ICON_FILES})
qt_add_translations(waybar-menus TS_FILES i18n/waybar-menus_ru.ts RESOURCE_PREFIX /i18n)

enable_testing()
find_package(Qt6 REQUIRED COMPONENTS Test)
qt_add_executable(test_volume tests/test_volume.cpp)
target_link_libraries(test_volume PRIVATE audio-volume Qt6::Test)
add_test(NAME volume COMMAND test_volume)
qt_add_executable(test_system tests/test_system.cpp)
target_link_libraries(test_system PRIVATE system-stats Qt6::Test)
add_test(NAME system COMMAND test_system)
qt_add_executable(test_time tests/test_time.cpp)
target_link_libraries(test_time PRIVATE time-core Qt6::Test)
add_test(NAME time COMMAND test_time)
qt_add_executable(test_slider tests/test_slider.cpp src/modules/audio/volume_widgets.cpp src/core/widgets.cpp src/core/theme.cpp src/core/icons.cpp src/core/settings.cpp)
target_link_libraries(test_slider PRIVATE audio-volume Qt6::Widgets Qt6::Svg Qt6::DBus Qt6::Test)
add_test(NAME slider COMMAND test_slider)
set_tests_properties(slider PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
# Maintainer check, absent from the published sources: the palettes must match their definitions.
set(DESIGN_SYSTEM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../design-system CACHE PATH "Palette definitions checkout")
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_palettes.py AND EXISTS ${DESIGN_SYSTEM_DIR}/VERSION)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME palettes_current COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_palettes.py ${DESIGN_SYSTEM_DIR} --check)
endif()
qt_add_executable(test_autoswitch tests/bluetooth/test_autoswitch.cpp src/modules/bluetooth/autoswitch.cpp)
target_include_directories(test_autoswitch PRIVATE src)
target_link_libraries(test_autoswitch PRIVATE Qt6::Core Qt6::Test)
add_test(NAME bluetooth_autoswitch COMMAND test_autoswitch)

add_test(NAME bar_status COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_bar_status.sh $<TARGET_FILE:waybar-menus>)

add_test(NAME legacy_command COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_legacy_command.sh $<TARGET_FILE:waybar-menus>)

qt_add_executable(test_bluetooth tests/bluetooth/test_bluetooth.cpp ${BLUETOOTH_SOURCES} src/core/application.cpp
    src/core/icons.cpp src/core/popup_page.h src/core/settings.cpp src/core/theme.cpp src/core/waybar.cpp src/core/widgets.cpp)
target_include_directories(test_bluetooth PRIVATE src)
target_link_libraries(test_bluetooth PRIVATE Qt6::Widgets Qt6::Svg Qt6::DBus Qt6::Network Qt6::Test)
add_test(NAME bluetooth COMMAND test_bluetooth)

# The Bluetooth tests below use a fake org.bluez on a private bus and a redirected rfkill; the
# real system bus and radio are not touched.
find_program(DBUS_RUN_SESSION dbus-run-session REQUIRED)
set(PRIVATE_BUS ${DBUS_RUN_SESSION} --config-file=${CMAKE_CURRENT_SOURCE_DIR}/tests/bluetooth/dbus.conf --)
qt_add_executable(fake_bluez tests/bluetooth/fake_bluez_main.cpp tests/bluetooth/fake_bluez.cpp)
target_include_directories(fake_bluez PRIVATE src)
target_link_libraries(fake_bluez PRIVATE Qt6::Core Qt6::DBus)
qt_add_executable(test_bluetooth_bus tests/bluetooth/test_bluetooth_bus.cpp tests/bluetooth/fake_bluez.cpp
    ${BLUETOOTH_SOURCES} src/core/application.cpp src/core/icons.cpp src/core/popup_page.h src/core/settings.cpp
    src/core/theme.cpp src/core/waybar.cpp src/core/widgets.cpp)
target_include_directories(test_bluetooth_bus PRIVATE src)
target_link_libraries(test_bluetooth_bus PRIVATE Qt6::Widgets Qt6::Svg Qt6::DBus Qt6::Network Qt6::Test)
qt_add_resources(test_bluetooth_bus test_icons PREFIX / FILES ${AUDIO_ICON_FILES})
add_test(NAME bluetooth_bus COMMAND ${PRIVATE_BUS} $<TARGET_FILE:test_bluetooth_bus>)
add_test(NAME bluetooth_bar COMMAND ${PRIVATE_BUS} bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_bluetooth_bar.sh
    $<TARGET_FILE:waybar-menus> $<TARGET_FILE:fake_bluez>)
# The status process against a fake sound server, found through its own runtime directory.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME bluetooth_autoswitch_process COMMAND ${PRIVATE_BUS} ${Python3_EXECUTABLE} -I
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/bluetooth/test_autoswitch_process.py $<TARGET_FILE:waybar-menus>)
set_tests_properties(bluetooth_bus bluetooth_bar bluetooth_autoswitch_process PROPERTIES TIMEOUT 120)

# Names kept for configurations written for audio-control: the command and the script.
set(COMPAT_DIR ${CMAKE_CURRENT_BINARY_DIR}/compat)
file(MAKE_DIRECTORY ${COMPAT_DIR})
file(CREATE_LINK waybar-menus ${COMPAT_DIR}/audio-control SYMBOLIC)
file(CREATE_LINK ../waybar-menus/bluetooth_audio_autoswitch.sh ${COMPAT_DIR}/bluetooth_audio_autoswitch.sh SYMBOLIC)

install(TARGETS waybar-menus RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${COMPAT_DIR}/audio-control DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS scripts/bluetooth_audio_autoswitch.sh DESTINATION ${CMAKE_INSTALL_DATADIR}/waybar-menus)
install(FILES ${COMPAT_DIR}/bluetooth_audio_autoswitch.sh DESTINATION ${CMAKE_INSTALL_DATADIR}/audio-control)
install(DIRECTORY examples DESTINATION ${CMAKE_INSTALL_DATADIR}/waybar-menus)
install(FILES LICENSE THIRD-PARTY-NOTICES.md icons/Bootstrap-Icons-MIT.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/waybar-menus)
