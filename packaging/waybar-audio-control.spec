Name:           waybar-audio-control
Version:        0.2.0
Release:        1%{?dist}
Summary:        Speaker and microphone control for Waybar on Sway
License:        MIT
URL:            https://github.com/nir0k/waybar-audio-control
Source0:        %{url}/archive/v%{version}/%{name}-%{version}.tar.gz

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
BuildRequires:  pkgconfig(libcanberra)
BuildRequires:  pkgconfig(libpulse)

Recommends:     waybar
Recommends:     sway
Recommends:     pulseaudio-utils
Recommends:     sound-theme-freedesktop

%description
Two Waybar modules for the speaker and the microphone, media key commands and a
popup with levels, device selection and per-application volume, and a sound
settings window with ports and card profiles. The command is called audio-control.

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
%license %{_datadir}/licenses/audio-control/
%doc README.md
%{_bindir}/audio-control
%{_datadir}/audio-control/

%changelog
* Thu Dec 10 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.2.0-1
- Add the sound settings window and the volume change sound

* Thu Dec 10 2026 nir0k <57006970+nir0k@users.noreply.github.com> - 0.1.0-1
- Initial package
