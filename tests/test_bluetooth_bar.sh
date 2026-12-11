#!/usr/bin/env bash
# Checks the Bluetooth bar module against a fake org.bluez on a private bus and a redirected
# rfkill: the JSON of its states, the settings, and the service disappearing and returning.
# Run as: dbus-run-session --config-file=tests/bluetooth/dbus.conf -- test_bluetooth_bar.sh <program> <fake_bluez>
set -euo pipefail

program="$(realpath "$1")"
fake="$(realpath "$2")"
work="$(mktemp -d)"
pids=()
# Ends the processes this test started and removes its files.
cleanup() {
  for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; done
  rm -rf "$work"
}
trap cleanup EXIT
export HOME="$work/home" XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" XDG_RUNTIME_DIR="$work/run"
export LANG=C.UTF-8 LC_ALL=C.UTF-8 LANGUAGE=
# The status process switches sound devices; it must not reach the sound server of the session.
unset PULSE_SERVER PULSE_RUNTIME_PATH PIPEWIRE_REMOTE PIPEWIRE_RUNTIME_DIR
export DBUS_SYSTEM_BUS_ADDRESS="${DBUS_SESSION_BUS_ADDRESS:?run under dbus-run-session}"
export WAYBAR_MENUS_RFKILL_DEVICE="$work/rfkill/device" WAYBAR_MENUS_RFKILL_SYSFS="$work/rfkill/sysfs"
mkdir -p "$HOME" "$XDG_RUNTIME_DIR" "$XDG_CONFIG_HOME/waybar-menus" "$work/rfkill/sysfs"
chmod 700 "$XDG_RUNTIME_DIR"
settings="$XDG_CONFIG_HOME/waybar-menus/settings.ini"
output="$work/status"

# Prints a message and stops the test.
fail() {
  echo "FAIL: $1" >&2
  [[ -f $output ]] && cat "$output" >&2
  exit 1
}

# Waits until the newest line of the status module contains the text.
expect() {
  for _ in $(seq 100); do
    [[ $(tail -n 1 "$output") == *"$1"* ]] && return
    sleep 0.05
  done
  fail "expected $1"
}

# Replaces the settings file, which the module notices.
configure() {
  printf '%b' "$1" >"$settings.new"
  mv "$settings.new" "$settings"
}

"$program" bluetooth status >"$output" &
pids+=($!)
expect '"class":["off","unavailable"]'

"$fake" "$work/rfkill" one &
service=$!
pids+=("$service")
expect '"class":["connected"]'
expect '78%'
expect 'Aurora Headphones'

configure '[bluetooth]\nbar-battery=false\n'
for _ in $(seq 100); do [[ $(tail -n 1 "$output") != *%* ]] && break; sleep 0.05; done
[[ $(tail -n 1 "$output") != *%* ]] || fail "battery switched off"
configure '[appearance]\nbar-icons=design-system\nlanguage=ru\n'
expect '"design","BluetoothConnected"'
expect '"text":"78%"'
configure '[bluetooth]\nbar=false\n'
expect '{"text":""}'
configure ''
expect '"class":["connected"]'

kill "$service"
expect '"unavailable"'
"$fake" "$work/rfkill" two &
service=$!
pids+=("$service")
expect '"class":["connected"]'
[[ $(tail -n 1 "$output") != *%* ]] || fail "no charge with two devices"
kill "$service"
expect '"unavailable"'
"$fake" "$work/rfkill" off &
pids+=($!)
expect '"class":["off"]'

"$program" bluetooth export-bar-icons || fail "export"
for name in Bluetooth BluetoothOff BluetoothConnected BluetoothOff-unavailable; do
  [[ -s "$XDG_DATA_HOME/waybar-menus/bar-icons/$name.svg" ]] || fail "icon $name"
done
echo "PASS"
