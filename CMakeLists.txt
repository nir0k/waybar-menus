cmake_minimum_required(VERSION 3.28)
project(audio-control VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Svg DBus Network LinguistTools)
find_package(LayerShellQt 6 REQUIRED)
find_package(KF6PulseAudioQt 1.6 REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(CANBERRA REQUIRED IMPORTED_TARGET libcanberra)
pkg_check_modules(PULSE REQUIRED IMPORTED_TARGET libpulse)

add_library(audio-core STATIC src/core/volume.cpp)
target_include_directories(audio-core PUBLIC src)
target_link_libraries(audio-core PUBLIC Qt6::Core)

qt_add_executable(audio-control
    src/main.cpp
    src/audio/audio_service.cpp
    src/audio/feedback.cpp
    src/bar/bar_commands.cpp
    src/bar/bar_icons.cpp
    src/mixer/level_meter.cpp
    src/mixer/mixer_window.cpp
    src/settings/settings.cpp
    src/ui/icons.cpp
    src/ui/theme.cpp
    src/ui/widgets.cpp
    src/osd/notification.cpp
    src/osd/osd.cpp
    src/osd/osd_window.cpp
    src/popup/apps_section.cpp
    src/popup/popup_window.cpp
    src/popup/settings_view.cpp
    src/popup/sound_view.cpp
)
target_compile_options(audio-control PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(audio-control PRIVATE audio-core Qt6::Widgets Qt6::Svg Qt6::DBus Qt6::Network LayerShellQt::Interface KF6::PulseAudioQt PkgConfig::CANBERRA PkgConfig::PULSE)

set(AUDIO_ICONS VolumeMuted VolumeLow VolumeMedium VolumeHigh Microphone MicrophoneMuted Settings ChevronDown ChevronRight Close Back Reset)
set(AUDIO_ICON_FILES "")
foreach(name IN LISTS AUDIO_ICONS)
    list(APPEND AUDIO_ICON_FILES icons/${name}.svg)
endforeach()
qt_add_resources(audio-control icons PREFIX / FILES ${AUDIO_ICON_FILES})
qt_add_translations(audio-control TS_FILES i18n/audio-control_ru.ts RESOURCE_PREFIX /i18n)

enable_testing()
find_package(Qt6 REQUIRED COMPONENTS Test)
qt_add_executable(test_volume tests/test_volume.cpp)
target_link_libraries(test_volume PRIVATE audio-core Qt6::Test)
add_test(NAME volume COMMAND test_volume)
qt_add_executable(test_slider tests/test_slider.cpp src/ui/widgets.cpp src/ui/theme.cpp src/ui/icons.cpp src/settings/settings.cpp)
target_link_libraries(test_slider PRIVATE audio-core Qt6::Widgets Qt6::Svg Qt6::DBus Qt6::Test)
add_test(NAME slider COMMAND test_slider)
set_tests_properties(slider PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
# Maintainer check, absent from the published sources: the palettes must match their definitions.
set(DESIGN_SYSTEM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../design-system CACHE PATH "Palette definitions checkout")
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_palettes.py AND EXISTS ${DESIGN_SYSTEM_DIR}/VERSION)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME palettes_current COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tools/generate_palettes.py ${DESIGN_SYSTEM_DIR} --check)
endif()
add_test(NAME bluetooth_autoswitch COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_bluetooth_autoswitch.sh)

install(TARGETS audio-control RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(PROGRAMS scripts/bluetooth_audio_autoswitch.sh DESTINATION ${CMAKE_INSTALL_DATADIR}/audio-control)
install(DIRECTORY examples DESTINATION ${CMAKE_INSTALL_DATADIR}/audio-control)
install(FILES LICENSE THIRD-PARTY-NOTICES.md icons/Bootstrap-Icons-MIT.txt DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/audio-control)
