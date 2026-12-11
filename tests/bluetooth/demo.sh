#!/usr/bin/env bash
# An isolated demo of the Bluetooth module: a headless sway with waybar, a private D-Bus, a fake
# org.bluez with invented devices and a redirected rfkill. The real adapter, buses, radio switch,
# settings and display are not used. Needs sway, waybar,
# dbus-run-session and python3, and a built tree.
#
# Usage: demo.sh [build directory] [none|one|two|off|noadapter|long]
# It prints a file to source in another shell and runs until interrupted. In that shell:
#   "$MENUS" bluetooth popup                  open or close the popup
#   "$MENUS" settings bluetooth               the settings section
#   grim shot.png                             take a picture
#   click X Y                                 click at that point of the 1280x800 output
#   key escape|return|tab|space; digits 1234  press keys
#   fake Incoming|HardBlock|RemoveAdapter     events of the fake service
# Set DEMO_LANGUAGE=ru or DEMO_ICONS=design-system to change the settings of the demo.
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/../.." && pwd)"

if [[ ${1:-} != --inner ]]; then
  build="$(realpath "${1:-$root/build}")"
  exec env -u WAYLAND_DISPLAY -u DISPLAY -u SWAYSOCK -u DBUS_SYSTEM_BUS_ADDRESS \
    dbus-run-session --config-file="$here/dbus.conf" -- bash "${BASH_SOURCE[0]}" --inner "$build" "${2:-one}"
fi

build="$2"
scenario="$3"
work="$(mktemp -d "${TMPDIR:-/tmp}/waybar-menus-demo.XXXXXX")"
pids=()
# Ends what the demo started and removes its files.
cleanup() {
  for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; done
  rm -rf "$work"
}
trap cleanup EXIT
trap 'exit 0' INT TERM

fonts="$HOME/.local/share/fonts"
export HOME="$work/home"
export XDG_CONFIG_HOME="$HOME/.config" XDG_DATA_HOME="$HOME/.local/share" XDG_CACHE_HOME="$HOME/.cache" XDG_RUNTIME_DIR="$work/run"
export DBUS_SYSTEM_BUS_ADDRESS="$DBUS_SESSION_BUS_ADDRESS"
export WAYBAR_MENUS_RFKILL_DEVICE="$work/rfkill/device" WAYBAR_MENUS_RFKILL_SYSFS="$work/rfkill/sysfs"
export LANG=C.UTF-8 LC_ALL=C.UTF-8 LANGUAGE=
# The status module switches sound devices; it must not reach the sound server of the session.
unset PULSE_SERVER PULSE_RUNTIME_PATH PIPEWIRE_REMOTE PIPEWIRE_RUNTIME_DIR
mkdir -p "$XDG_CONFIG_HOME/waybar-menus" "$XDG_CONFIG_HOME/waybar" "$XDG_DATA_HOME" "$XDG_RUNTIME_DIR" "$work/rfkill/sysfs" "$work/bin"
chmod 700 "$XDG_RUNTIME_DIR"
if [[ -d $fonts ]]; then
  ln -s "$fonts" "$XDG_DATA_HOME/fonts"
else
  echo "Warning: $fonts does not exist; without a Nerd Font installed system-wide the bar shows boxes." >&2
fi
printf '[appearance]\ntheme=dark\nlanguage=%s\nbar-icons=%s\n' "${DEMO_LANGUAGE:-en}" "${DEMO_ICONS:-current}" \
  >"$XDG_CONFIG_HOME/waybar-menus/settings.ini"

cp "$root/examples/waybar.css" "$XDG_CONFIG_HOME/waybar/style.css"
printf '%s\n' 'window#waybar { background: #282828; color: #ebdbb2; font-family: "FiraCode Nerd Font", monospace; font-size: 10pt; }' \
  >>"$XDG_CONFIG_HOME/waybar/style.css"
cat >"$XDG_CONFIG_HOME/waybar/config" <<CONFIG
{ "layer": "top", "position": "top", "height": 28,
  "modules-right": ["custom/bluetooth", "custom/time-local"],
  "custom/bluetooth": { "exec": "$build/waybar-menus bluetooth status", "return-type": "json",
    "restart-interval": 5, "exec-on-event": false, "on-click": "$build/waybar-menus bluetooth popup" },
  "custom/time-local": { "exec": "$build/waybar-menus time status local", "return-type": "json", "restart-interval": 5 }
}
CONFIG

"$build/fake_bluez" "$work/rfkill" "$scenario" &
pids+=($!)

printf 'output HEADLESS-1 resolution 1280x800 position 0 0 bg #3c3836 solid_color\nseat * hide_cursor 100\n' >"$work/sway.conf"
WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman sway -c "$work/sway.conf" >"$work/sway.log" 2>&1 &
pids+=($!)
sway=$!
for _ in $(seq 100); do
  socket="$(find "$XDG_RUNTIME_DIR" -maxdepth 1 -name 'sway-ipc.*.sock' -print -quit)"
  display="$(find "$XDG_RUNTIME_DIR" -maxdepth 1 -name 'wayland-[0-9]' -print -quit)"
  [[ -n $socket && -n $display ]] && break
  sleep 0.1
done
[[ -n ${socket:-} && -n ${display:-} ]] || { cat "$work/sway.log" >&2; exit 1; }
export SWAYSOCK="$socket" WAYLAND_DISPLAY="${display##*/}"

# Created before the clients, which then see a seat with a pointer and a keyboard from the start.
mkfifo "$work/input"
python3 -I "$here/demo_input.py" "$work/input" 1280 800 >"$work/input.log" 2>&1 &
pids+=($!)
for _ in $(seq 50); do grep -q ready "$work/input.log" && break; sleep 0.1; done
grep -q ready "$work/input.log" || { cat "$work/input.log" >&2; exit 1; }

waybar >"$work/waybar.log" 2>&1 &
pids+=($!)

{
  for name in HOME XDG_CONFIG_HOME XDG_DATA_HOME XDG_CACHE_HOME XDG_RUNTIME_DIR DBUS_SESSION_BUS_ADDRESS \
    DBUS_SYSTEM_BUS_ADDRESS WAYBAR_MENUS_RFKILL_DEVICE WAYBAR_MENUS_RFKILL_SYSFS SWAYSOCK WAYLAND_DISPLAY LANG LC_ALL; do
    printf 'export %s=%q\n' "$name" "${!name}"
  done
  printf 'unset DISPLAY\nexport MENUS=%q\n' "$build/waybar-menus"
  printf 'INPUT=%q\n' "$work/input"
  # Writing to the FIFO would block for ever once the demo has ended.
  echo 'send() { timeout 2 bash -c '\''echo "$0" >"$1"'\'' "$1" "$INPUT"; }'
  echo 'click() { send "click $1 $2"; }'
  echo 'key() { send "key $1"; }'
  echo 'digits() { send "type $1"; }'
  echo 'fake() { gdbus call --system --dest org.bluez --object-path /demo --method "waybarmenus.FakeBluez.$1" >/dev/null; }'
} >"$work/env"
echo "Demo is running; in another shell: source $work/env"
wait "$sway"
