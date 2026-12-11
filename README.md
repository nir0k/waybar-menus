# waybar-menus

Menus for [Waybar](https://github.com/Alexays/Waybar) on [Sway](https://swaywm.org/), each a module of one program, `waybar-menus`. There are four modules. `time` is the local clock and a second one for another time zone, with a popup of time zones, a month calendar and holidays. `system` shows processor load, memory, GPU load and disk space in the bar and opens a popup with their history, the heaviest processes and every partition; it also has a temperature module with a popup of its own. `bluetooth` is a bar icon with a popup to switch Bluetooth, connect devices and pair new ones; it also makes a newly connected headset the default output and input. `audio` is two bar modules for the speaker and the microphone, media key commands and a small popup with levels, device selection and per-application volume. It is written in C++20 with Qt 6 Widgets, layer-shell-qt, pulseaudio-qt and KHolidays, talks to BlueZ over D-Bus, and its interface is available in English and Russian.

The project was called `waybar-audio-control` until version 0.3.0; see [Upgrading from audio-control](#upgrading-from-audio-control).

<img src="docs/screenshots/bar.png" width="602" alt="The bar modules: temperatures, system, sound and the two clocks">

The screenshots show the Warm palette in dark mode with the example bar style. They were taken in an isolated session with invented sound devices, Bluetooth devices, applications and processes.

## Time module

- Two bar modules: the local date and time, and a second clock such as `MSK 15:05`. The second one is empty, which hides it, until a time zone is chosen or while it is switched off. Both follow suspend, daylight saving and a changed system time zone.
- A click on either opens one popup: the current time and date, the chosen time zones with their difference from yours, and a month calendar. The arrows, the wheel over the calendar and Page Up and Page Down change the month; "Today" or Home returns. It closes like the audio popup.
- The settings choose the date format of the bar, 12 or 24 hours, the second zone and its label, further zones for the popup, the first day of the week and week numbers.
- Holidays come from [KHolidays](https://invent.kde.org/frameworks/kholidays). Any number of its regional calendars can be added; days off are red and have a dot, the names are listed under the month and shown in a tooltip, in the language of the calendar. Observances that are working days can be marked too. Working days moved by a government decree may be missing. Events of personal calendars are not shown.

<img src="docs/screenshots/calendar.png" width="308" alt="The calendar popup with further time zones, week numbers and holidays">

## System module

- The bar shows processor load, memory in use, GPU load and the free (or used) share of one filesystem, updated every 2 seconds. Each item can be hidden in the settings; one always stays, so the popup can be opened. The icon and the value turn yellow at the warning threshold and coral red at the critical one, the value in bold, and the background stays; the colours come from the style sheet.
- A click on any of them opens one popup: processor load with a 5-minute graph and a bar per thread, GPU load with a graph and video memory, memory (used, cache, available, swap) with its graph, free space of every partition, and the five heaviest programs by processor time and by memory (processes of one name are summed, so memory they share is counted more than once). It closes like the audio popup. It cannot end a process.
- The GPU is shown only if its driver reports `gpu_busy_percent` in sysfs, as `amdgpu` does. With several such cards the one with the most video memory is taken. Other drivers, including the proprietary NVIDIA one, are not supported: the module and the card are absent. No per-process GPU use.
- Temperatures are a separate module, `custom/system-temperature`: processor and graphics card as `39°C|43°C`, each value bold and yellow from its warning threshold, bold and coral red from its critical one; the icon and the background do not change. A click on it opens a popup of its own with their 5-minute graphs, on which the warning and critical thresholds are drawn, the junction and video memory temperatures and the fan speed of the card, and the temperature of NVMe drives (SATA drives need the `drivetemp` driver). The processor is read from `k10temp`, `zenpower` or `coretemp`, preferring `Tdie` over `Tctl`; the card from `amdgpu`. A missing sensor is left out. Motherboard sensors and case fans are not read.
- Processor shares of processes are of the whole machine, so 100 % means every thread is busy. Processes are scanned only while the popup is open.
- The history lives in the runtime directory of the session, so it starts empty after a login. It is collected by the bar modules, without a separate daemon; a pause shows as a gap.
- A filesystem on a block device is listed once, at its shortest mount point. `/boot` and `/boot/efi` are hidden unless enabled; `tmpfs` and zram are not listed.

<img src="docs/screenshots/system.png" width="830" alt="The system popup with processor, memory, GPU and disks">

<img src="docs/screenshots/temperatures.png" width="420" alt="The temperature popup with graphs of the processor and the graphics card">

The bar with values past their thresholds (lowered for the picture): yellow is a warning, coral red is critical.

<img src="docs/screenshots/bar-thresholds.png" width="602" alt="The bar with warning and critical values">

## Bluetooth module

- One bar icon with three states: off, on with nothing connected, and connected. Without an adapter or the Bluetooth service it shows the dimmed "off" icon and picks the service up when it appears. The battery charge is shown next to the icon only when exactly one device is connected and BlueZ reports it; the tooltip lists the connected devices.
- A click opens a popup with the power switch, the connected devices with their charge, and the paired devices with "Connect" or "Disconnect". The bin button forgets a device after a confirmation that names it. Each device has an icon of its type.
- Switching off blocks the radio with `rfkill` and powers the adapter down, so Bluetooth stays off after a restart; switching on removes a software block, also one made by another program. A hardware switch or key cannot be overridden: the popup says so.
- "Add device" shows nearby devices that announce a name. Search, visibility and pairing of this computer are on only while this view is open and are restored when it is left or the popup closes. A phone can also start the pairing from its side while the view is open.
- Pairing asks for a PIN or passkey, shows the code to type, or asks to compare codes. The paired device is trusted, so it may reconnect by itself, and is connected. While a pairing is in progress a click outside the popup does not close it; Escape and the close button cancel the pairing.
- The popup answers pairing requests only while it is open. Closed, the module handles none; another Bluetooth agent in the session, such as the one of Blueman, keeps working as before.
- A newly connected Bluetooth headset becomes the default output and input once, and the streams that are already playing move to it. A choice you make afterwards is kept, and switching between the music and headset profiles is not a new connection. A device that appears more than 15 seconds after the headset is left alone. The "Switch sound to a connected headset" setting turns this off and applies at once; switching it on does not move the sound to a headset that is already connected. With the setting off the sound system may still return to the last chosen device on its own, which can be the headset.
- The switching is done by the `waybar-menus bluetooth status` process of the bar module, so it works while the module is in the Waybar configuration, also when the settings hide it from the bar. With several bars only one process switches, and another takes over if it ends.
- It needs no tray applet. The audio profile of a headset is chosen in the sound settings window.

| Devices | Adding a device |
| --- | --- |
| <img src="docs/screenshots/bluetooth.png" width="392" alt="The Bluetooth popup with a connected headset and paired devices"> | <img src="docs/screenshots/bluetooth-add.png" width="392" alt="The view for adding a device, asking to compare a code"> |

## Features of the audio module

- The bar shows the speaker (icon, optionally with percent) and the microphone (on or off). Scrolling over the speaker changes the volume by 5 %; scrolling over the microphone does nothing.
- A click on either module opens the popup. A click outside it, Escape, the close button or a second click on the module closes it.
- The popup has a slider and a mute button for the speaker, the microphone and each application that is playing. A click on a slider's track jumps to that point.
- Choosing a device makes it the default and moves the streams that are already running. A device with several ports is listed once per port; a port with nothing plugged in is shown but cannot be selected.
- The reset button next to "Applications" returns every application to 100 % and unmutes it; devices are not changed.
- The "Sound settings" window has three tabs. "Output" and "Input" show every device with its volume, mute, default choice, port and card profile (for example the Bluetooth codec or headset mode, or Pro Audio); the port choice appears when a device has more than one port; inputs also have a live level meter, and the window records from the inputs only while the "Input" tab is on screen. Devices with nothing plugged in are dimmed, marked "Not connected" and listed last. "Applications" holds the volume of every application and the "Reset levels" button. The window replaces `pavucontrol` for these tasks. Ctrl+Tab switches tabs.
- Releasing or clicking a speaker slider in the popup or the window, or adjusting it with the keyboard or wheel, plays the desktop theme's volume sound on that output. It can be switched off. Scrolling on the bar and the media keys stay silent.
- In a list that can be scrolled (the sound settings window, a long application list in the popup) the wheel scrolls the list and does not change the slider under the pointer.
- The controls stop at 100 %. Reaching 0 % mutes; raising the volume or unmuting restores sound.
- A volume or mute change made from the bar or the media keys sends a desktop notification with a progress bar that replaces the previous one. Without a notification service the program shows its own hint instead. Nothing is shown while the popup is open, and the notification can be switched off.
- Four colour palettes, shared by the popups and windows of all modules: Warm, GitHub, GitHub Dimmed and Monokai.

| Sound popup | Volume notification |
| --- | --- |
| <img src="docs/screenshots/popup.png" width="336" alt="The sound popup"> | <img src="docs/screenshots/notification.png" width="306" alt="A volume notification of dunst"> |

The sound settings window:

| Output | Input |
| --- | --- |
| <img src="docs/screenshots/sound-settings.png" width="400" alt="The Output tab: default device, port, card profile and a device that is not connected"> | <img src="docs/screenshots/sound-settings-input.png" width="400" alt="The Input tab with level meters"> |
| Applications | Card profile list |
| <img src="docs/screenshots/sound-settings-applications.png" width="400" alt="The Applications tab"> | <img src="docs/screenshots/sound-settings-profiles.png" width="400" alt="The open list of profiles of a headset"> |

## Requirements

Tested on Fedora 44 with Sway 1.11, Waybar 0.15 and PipeWire with `pipewire-pulse` and WirePlumber. Other distributions, compositors and sound servers have not been tested.

To build you need a C++20 compiler, CMake 3.28 or newer, Ninja, Python 3 (for the tests), Qt 6.8 or newer (Base, Svg, Tools), layer-shell-qt 6, pulseaudio-qt 1.6 or newer, KHolidays 6, libpulse and libcanberra. The tests also need `dbus-run-session`. On Fedora:

```sh
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel qt6-qtsvg-devel qt6-qttools-devel qt6-linguist layer-shell-qt-devel pulseaudio-qt-qt6-devel kf6-kholidays-devel pulseaudio-libs-devel libcanberra-devel dbus-daemon python3
```

At run time:

- A [Nerd Font](https://www.nerdfonts.com/) for the default bar icons, for example FiraCode Nerd Font or Symbols Nerd Font. Without one, choose the built-in bar icons in the settings.
- Optional: a notification service such as dunst or mako, for the volume notifications.
- Optional: a sound theme such as `sound-theme-freedesktop`, for the volume change sound.
- For the Bluetooth module: BlueZ with its service running (Fedora package `bluez`) and, to keep Bluetooth off after a restart, write access to `/dev/rfkill`.

## Install the RPM

The [releases page](https://github.com/nir0k/waybar-menus/releases) has a package built for Fedora 44 on x86_64. It is not signed and does not update by itself.

```sh
sudo dnf install https://github.com/nir0k/waybar-menus/releases/download/v0.10.0/waybar-menus-0.10.0-1.fc44.x86_64.rpm
```

The package installs into `/usr`, while the examples and commands below assume a source build in `~/.local`. With the package, replace `~/.local/bin/waybar-menus` with `waybar-menus` and take the examples from `/usr/share/waybar-menus/`. Bar icons are written to `~/.local/share/waybar-menus/bar-icons/`. Remove it with `sudo dnf remove waybar-menus`.

To build the package yourself, see [`packaging/waybar-menus.spec`](packaging/waybar-menus.spec).

## Upgrading from audio-control

The `waybar-menus` package replaces `waybar-audio-control`; install it with `sudo dnf install` as above and restart Waybar. Existing configurations keep working:

- The `audio-control` command and its arguments stay as a link to `waybar-menus`.
- `/usr/share/audio-control/bluetooth_audio_autoswitch.sh` stays as a link to the former Bluetooth script, which now does nothing (see [Upgrading from the Bluetooth script](#upgrading-from-the-bluetooth-script)).
- On the first run the settings and custom icons in `~/.config/audio-control/` are copied to `~/.config/waybar-menus/`. The old files are not changed or deleted, and later edits to them have no effect.
- While `~/.local/share/audio-control/bar-icons/` exists, the built-in bar icons are written there too, so an older `style.css` keeps showing them.

To move to the new names, use the commands and paths of the current [`examples`](examples). A window rule for the sound settings window has to match the new application id `waybar-menus-mixer`.

## Upgrading from the Bluetooth script

Until version 0.9.0 a script, `bluetooth_audio_autoswitch.sh`, switched the sound to a connected headset. The Bluetooth module does this now. The file is still installed and does nothing, so an old `exec_always` line causes no error and cannot override the setting.

1. Remove the `exec_always` line with `bluetooth_audio_autoswitch.sh` from the Sway configuration.
2. Stop the copy that is still running, with `pkill -f bluetooth_audio_autoswitch.sh`, or log out. Until then the module leaves the switching to it, and the setting has no effect.
3. Restart Waybar and keep the `custom/bluetooth` module in its configuration.

A copy of the script kept elsewhere, for example in `~/.config/sway/scripts/`, is not changed by the installation: remove it and its line too.

## Build, test and install

```sh
git clone https://github.com/nir0k/waybar-menus.git
cd waybar-menus
cmake --preset release
cmake --build build
ctest --preset release
cmake --install build
```

The preset installs into `~/.local`:

| Path | Content |
| --- | --- |
| `~/.local/bin/waybar-menus` | The program |
| `~/.local/bin/audio-control` | Link to the program for older configurations |
| `~/.local/share/waybar-menus/bluetooth_audio_autoswitch.sh` | The former Bluetooth script, which does nothing |
| `~/.local/share/audio-control/bluetooth_audio_autoswitch.sh` | Link to the script for older configurations |
| `~/.local/share/waybar-menus/examples/` | Waybar and Sway configuration examples |
| `~/.local/share/licenses/waybar-menus/` | License and third-party notices |

For another location add `-DCMAKE_INSTALL_PREFIX=/your/prefix` to the first `cmake` command and adjust the paths in the examples.

## Set up the desktop

The installer does not change your configuration. Back up your files, then merge the examples.

### Waybar

Add the modules from [`examples/waybar.jsonc`](examples/waybar.jsonc) to `~/.config/waybar/config`, put `"group/audio"`, `"group/system"`, `"custom/system-temperature"`, `"custom/bluetooth"`, `"custom/time-local"` and `"custom/time-second"` into `modules-left`, `modules-center` or `modules-right`, and append [`examples/waybar.css`](examples/waybar.css) to `~/.config/waybar/style.css`. Then restart Waybar.

### Sway

Add the lines from [`examples/sway.conf`](examples/sway.conf) to `~/.config/sway/config` and run `swaymsg reload`. The Fedora default configuration and many others already bind the `XF86Audio*` keys; remove those bindings first.

### Notifications (dunst example)

Any freedesktop notification service works; its own settings decide where notifications appear and how they look. With dunst, make sure it runs in your session, for example with this line in the Sway configuration:

```
exec systemctl --user start dunst.service
```

The look in the screenshot comes from these `dunstrc` settings:

```ini
[global]
    font = Adwaita Sans 11
    width = 300
    height = (0, 200)
    origin = top-right
    offset = (16, 16)
    frame_width = 2
    corner_radius = 8
    padding = 6
    horizontal_padding = 8
    max_icon_size = 32
    progress_bar_height = 6
    format = "<b>%s</b>\n%b"
    highlight = "#FB923C"
    frame_color = "#55606C"

[urgency_low]
    background = "#1D232A"
    foreground = "#ECF9FF"
    timeout = 3
```

## Commands

```
waybar-menus audio popup                 open the popup, or close the open one
waybar-menus audio mixer                 open the sound settings window, or focus the open one
waybar-menus audio status output|input   print Waybar JSON and follow changes
waybar-menus audio volume up|down        change the default output by 5 %
waybar-menus audio mute output|input     toggle mute of the default device
waybar-menus audio export-bar-icons      write the built-in bar icons as SVG files
waybar-menus system popup                open the system popup, or close the open one
waybar-menus system temperatures         open the temperature popup, or close the open one
waybar-menus system status cpu|gpu|memory|disk|temperature
                                         print Waybar JSON every 2 seconds
waybar-menus system export-bar-icons     write its built-in bar icons as SVG files
waybar-menus time calendar               open the calendar popup, or close the open one
waybar-menus time status local|second    print Waybar JSON and follow the clock
waybar-menus bluetooth popup             open the Bluetooth popup, or close the open one
waybar-menus bluetooth status            print Waybar JSON and follow changes
waybar-menus bluetooth export-bar-icons  write its built-in bar icons as SVG files
waybar-menus settings [general|audio|system|temperature|time|bluetooth]
                                         open the settings popup on a section,
                                         or switch the open one to it
```

The name `audio-control` is a link to the same program and takes the commands without `waybar-menus audio`, as before.

## Configuration

Preferences are edited in one settings popup and stored in `~/.config/waybar-menus/settings.ini`. It lists its sections at the left: "General", shared by all modules, "Sound", "System" (processor, GPU, memory and disks), "Temperatures", "Time" and "Bluetooth". "Temperatures" is absent without a processor or GPU sensor. The gear in a popup closes the popup and opens the settings on the section of that popup; `waybar-menus settings` with another section switches the open card to it. Changes apply at once. It is a popup card like the others, not a window: it stands at the "Popup position", moves there as soon as that setting changes, scrolls where the output is too low or narrow, and closes with its close button, Escape or a click outside. Sway window rules do not apply to it. Ctrl+Tab and Ctrl+Shift+Tab switch sections. The sound settings window with devices, ports and profiles is a separate, normal window.

<img src="docs/screenshots/settings.png" width="644" alt="The settings popup on the General section">

The language is the one of the system, English or Russian, chosen in "General". It applies at once to the open settings and the bar modules, and to another popup or the sound settings window the next time it opens. Month and day names and number formats follow it; the date in the bar stays English, and the "As the system" first day of the week follows the system locale.

| Setting | Group and key | Values (default first) |
| --- | --- | --- |
| Popup position | `appearance/popup-position` | `top-right`, `top-left`, `top-center`, `bottom-right`, `bottom-left` |
| Bar icons: Nerd Font or Built-in | `appearance/bar-icons` | `current` (Nerd Font), `design-system` (built-in) |
| Palette | `appearance/palette` | `warm`, `github`, `github-dimmed`, `monokai` |
| Mode | `appearance/theme` | `system`, `light`, `dark` |
| Language | `appearance/language` | `system`, `en`, `ru` |
| Speaker in the bar | `audio/speaker` | `icon-percent`, `icon` |
| Volume notification | `audio/notification` | `true`, `false` |
| Slider volume sound | `audio/feedback` | `true`, `false` |
| Items in the bar | `system/bar-cpu`, `system/bar-gpu`, `system/bar-memory`, `system/bar-disk` | `true`, `false` |
| Temperatures in the bar | `system/bar-temperature` | `true`, `false` |
| Processor temperature thresholds, °C | `system/cpu-temperature-warning`, `system/cpu-temperature-critical` | `65`, `75` |
| GPU temperature thresholds, °C | `system/gpu-temperature-warning`, `system/gpu-temperature-critical` | `75`, `90` |
| GPU load thresholds | `system/gpu-warning`, `system/gpu-critical` | `80`, `95` |
| Disk in the bar | `system/disk-mount` | `/`, any mount point |
| Value of the disk | `system/disk-metric` | `free`, `used` |
| Boot partitions in the disk list | `system/show-boot` | `false`, `true` |
| Processor thresholds (load) | `system/cpu-warning`, `system/cpu-critical` | `70`, `90` |
| Memory thresholds (in use) | `system/memory-warning`, `system/memory-critical` | `75`, `90` |
| Disk thresholds (free space) | `system/disk-warning`, `system/disk-critical` | `20`, `10` |
| Second clock | `time/second-zone`, `time/second-label` | empty, an IANA id such as `Europe/Moscow`; empty label uses the abbreviation |
| Second clock in the bar | `time/bar-second` | `true`, `false` |
| Further time zones in the popup | `time/zones` | empty, IANA ids separated by commas |
| Date in the bar | `time/date-format` | `month-day`, `day-month`, `weekday`, `numeric` |
| 12-hour time | `time/hour12` | `false`, `true` |
| First day of the week | `time/week-start` | `system`, `monday`, `sunday` |
| Week numbers | `time/week-numbers` | `false`, `true` |
| Bluetooth in the bar | `bluetooth/bar` | `true`, `false` |
| Battery of the connected device in the bar | `bluetooth/bar-battery` | `true`, `false` |
| Switch sound to a connected headset | `bluetooth/audio-switch` | `true`, `false` |
| Holiday calendars | `time/holiday-regions` | empty, KHolidays codes such as `hu_hu, ru_ru` |
| Mark observances too | `time/observances` | `false`, `true` |

The popup position also applies to the program's own hint, but not to notifications. Palettes apply to the popups and windows only; a palette with a single variant disables the mode choice.

### Custom icons

To replace an icon without rebuilding, put an SVG with the same name into `~/.config/waybar-menus/icons/`: `VolumeMuted`, `VolumeLow`, `VolumeMedium`, `VolumeHigh`, `Microphone`, `MicrophoneMuted`, `Cpu`, `GpuCard`, `Memory`, `HardDrive`, `Temperature`, `Time`, `Check`, `Settings`, `ChevronDown`, `ChevronLeft`, `ChevronRight`, `Close`, `Reset`, `Bluetooth`, `BluetoothOff`, `BluetoothConnected`, `Headphones`, `Smartphone`, `Laptop`, `Desktop`, `Keyboard`, `Gamepad`, `Speaker`, `Mouse`, `Battery`, `Add`, `Delete` or `Back`. `currentColor` in the file is replaced with the colour in use. The popup picks the files up the next time it opens, and the built-in bar icons are regenerated when Waybar restarts. Notification icons are cached until you log out.

## Troubleshooting

- **The modules do not appear.** Run `~/.local/bin/waybar-menus audio status output` in a terminal: it should print a JSON line. Check that `group/audio` is listed in one of the module lists and run `waybar` from a terminal to see configuration errors.
- **Squares instead of icons.** Install a Nerd Font and check `font-family` in the style sheet, or choose the built-in bar icons.
- **The built-in bar icons are missing or invisible.** The paths in `waybar.css` assume the style sheet is in `~/.config/waybar/`. The sound icons are dark and need a light background; the system ones are light and need a dark one. A style sheet copied from an earlier version has no rules for the warning and critical icons: add them from `waybar.css`.
- **Media keys change the volume twice or not at all.** Remove other bindings of the same keys from the Sway configuration.
- **No notification.** Check that the setting is on, the popup is closed and `notify-send test` shows something.
- **The Waybar tooltip covers the notification.** The tooltip is drawn on top while the pointer is over the module; move the notifications lower with the service's offset setting.
- **The Bluetooth module is dimmed.** Check `systemctl status bluetooth` and that `bluetoothctl list` shows an adapter. The tooltip names which of the two is missing.
- **Pairing from a phone does nothing.** Open the popup and its "Add device" view first; another Bluetooth agent may take the request when that view is closed.
- **The sound does not switch to a headset.** Check that the setting is on, that `pgrep -af 'waybar-menus bluetooth status'` shows a process and that no copy of the former script is running (`pgrep -af bluetooth_audio_autoswitch`). A headset that is switched on has to appear as a `bluez_card` entry in `pactl list short cards` (Fedora package `pulseaudio-utils`).

## Uninstall

Remove the lines you added to the Waybar and Sway configuration, restart Waybar, then run this in the source directory, which still has the list of installed files:

```sh
xargs -d '\n' rm -f < build/install_manifest.txt
rm -rf ~/.local/share/waybar-menus ~/.local/share/licenses/waybar-menus ~/.config/waybar-menus
rm -rf ~/.local/share/audio-control ~/.config/audio-control
```

## Known limitations

- WirePlumber switches a Bluetooth headset back from a headset (HSP/HFP) profile to A2DP shortly after it is chosen if no application is recording. This happens with any mixer; the behaviour is controlled by the WirePlumber setting `bluetooth.autoswitch-to-headset-profile`.
- The sound settings window has no channel balance and no choice of device per application.
- The Bluetooth module is covered by tests with a simulated BlueZ service and radio switch only. It has not been verified with real pairing, real devices or a restart.
- If the popup is killed while the "Add device" view is open, this computer may stay visible until BlueZ ends it, by default after 180 seconds. The same timeout can end the visibility while the view stays open; the view then says so.
- The Bluetooth module works with one adapter, the first powered one.
- The switching to a connected headset is covered by tests with a simulated sound server only. It has not been verified with real Bluetooth hardware, including switching between the music and headset profiles.
- The Waybar tooltip is drawn over the top of the popup while the pointer stays on the module.
- Enter does not press the buttons of the sound popup; use Space or the mouse.
- Long device names are cut off, and the open device list can be wider than the popup.
- The bar notices a settings file that is replaced, as the popup does when saving, but not one that is edited in place; restart Waybar after editing it by hand.
- The built-in bar icons have fixed colours.
- The interface size is fixed.

## Design system deviations

- The settings are a popup card on a layer-shell overlay, not the dialog with a section list that the design system's settings pattern asks of a desktop application (SET-12 and the dialog form of its "Settings window"). The section list at the start is kept. This is a decision of the user for this project only, so that the settings open like the menus of the bar; the design system itself is unchanged.

## License

[MIT](LICENSE). Some icons come from Bootstrap Icons, see [third-party notices](THIRD-PARTY-NOTICES.md).
