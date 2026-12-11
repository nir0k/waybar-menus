Name:           waybar-menus
Version:        0.10.0
Release:        1%{?dist}
Summary:        Menus for Waybar on Sway: clock, system monitor, Bluetooth and sound control
License:        MIT
URL:            https://github.com/nir0k/waybar-menus
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

Obsoletes:      waybar-audio-control < 0.3.0
Provides:       waybar-audio-control = %{version}-%{release}

BuildRequires:  cmake >= 3.28
BuildRequires:  gcc-c++
BuildRequires:  cmake(Qt6Core)
BuildRequires:  cmake(Qt6Gui)
BuildRequires:  cmake(Qt6Widgets)
BuildRequires:  cmake(Qt6Svg)
BuildRequires:  cmake(Qt6DBus)
BuildRequires:  cmake(Qt6Network)
BuildRequires:  cmake(Qt6LinguistTools)
BuildRequires:  cmake(Qt6Test)
BuildRequires:  cmake(LayerShellQt)
BuildRequires:  cmake(KF6PulseAudioQt)
BuildRequires:  cmake(KF6Holidays)
BuildRequires:  pkgconfig(libcanberra)
BuildRequires:  pkgconfig(libpulse)
BuildRequires:  dbus-daemon
BuildRequires:  python3

Recommends:     waybar
Recommends:     sway
Recommends:     bluez
Recommends:     sound-theme-freedesktop

%description
Menus for Waybar. The time module has two clocks and a popup with time zones,
a calendar and holidays. The system module shows processor, memory, GPU and
disks in the bar and in a popup with their history, and temperatures in a module
and popup of their own. The Bluetooth module has a bar icon and a popup to
switch Bluetooth, connect and remove devices and pair new ones; a newly
connected headset can become the default output and input. The audio module
has two bar modules for the speaker and the microphone, media key commands, a
popup with levels, device selection and per-application volume, and a sound
settings window with ports and card profiles. The settings of all modules are in
one popup. The commands of audio-control, which it replaces, keep working.

%prep
%autosetup -n %{name}-%{version}

%build
%cmake
%cmake_build

%install
%cmake_install

%check
%ctest

%files
%license %{_datadir}/licenses/waybar-menus/
%doc README.md
%{_bindir}/waybar-menus
%{_bindir}/audio-control
%{_datadir}/waybar-menus/
%{_datadir}/audio-control/

%changelog
* Fri Dec 11 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.10.0-1
- Switch the sound to a newly connected headset in the Bluetooth module, with a setting to turn it off
- Keep the former Bluetooth script as an empty file for configurations that start it

* Fri Dec 11 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.9.0-1
- Add the Bluetooth module: a bar icon and a popup to switch Bluetooth, connect, pair and remove devices

* Thu Dec 10 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.8.0-1
- Add the time module: two clocks and a popup with time zones, a calendar and holidays

* Thu Dec 10 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.7.0-1
- Show temperatures in a popup of their own with the thresholds drawn on the graphs

* Thu Dec 10 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.6.0-1
- Add processor, graphics card and drive temperatures to the system module

* Thu Dec 10 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.5.1-1
- Show GPU load after memory in the bar
- Make the example system block compact and drop its dividers

* Thu Dec 10 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.5.0-1
- Move the settings of all modules from the popups into one settings window
- Add the GPU to the system module, and let each item be hidden from the bar

* Thu Dec 10 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.4.0-1
- Add the system module: processor, memory and disks

* Thu Dec 10 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.3.0-1
- Rename waybar-audio-control to waybar-menus and split the shared core from the audio module
- Keep the audio-control command and script paths and migrate its settings

* Thu Dec 10 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.2.0-1
- Add the sound settings window and the volume change sound

* Thu Dec 10 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.1.0-1
- Initial package
