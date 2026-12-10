#!/usr/bin/env bash
# Checks the audio-control command name and the one-time migration of its settings. Uses only
# commands that need neither a display nor a sound server.
set -euo pipefail

program="$(realpath "$1")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
export HOME="$work/home" XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" XDG_RUNTIME_DIR="$work/run"
mkdir -p "$HOME" "$XDG_RUNTIME_DIR" "$work/bin"
chmod 700 "$XDG_RUNTIME_DIR"
ln -s "$program" "$work/bin/audio-control"
ln -s "$program" "$work/bin/waybar-menus"

# Prints a message and stops the test.
fail() {
  echo "FAIL: $1" >&2
  exit 1
}

new="$XDG_CONFIG_HOME/waybar-menus"
old="$XDG_CONFIG_HOME/audio-control"

"$work/bin/waybar-menus" audio export-bar-icons || fail "new command syntax"
[[ ! -e "$new/settings.ini" ]] || fail "a fresh installation has nothing to migrate"
[[ -f "$XDG_DATA_HOME/waybar-menus/bar-icons/VolumeLow.svg" ]] || fail "bar icons"
[[ ! -e "$XDG_DATA_HOME/audio-control" ]] || fail "a fresh installation gets no old directory"

mkdir -p "$old/icons" "$XDG_DATA_HOME/audio-control/bar-icons"
printf '[bar]\nicons=design-system\nspeaker=icon\n[popup]\nposition=bottom-left\npalette=monokai\ntheme=dark\n[osd]\nenabled=false\n[sound]\nfeedback=false\n' >"$old/settings.ini"
echo '<svg viewBox="0 0 16 16"><path id="custom"/></svg>' >"$old/icons/VolumeLow.svg"
cp "$old/settings.ini" "$work/original.ini"

"$work/bin/audio-control" export-bar-icons || fail "old command syntax"
for line in popup-position=bottom-left palette=monokai theme=dark bar-icons=design-system speaker=icon notification=false feedback=false; do
  grep -qx "$line" "$new/settings.ini" || fail "migrated value $line"
done
cmp -s "$old/settings.ini" "$work/original.ini" || fail "the old settings are untouched"
[[ -f "$old/icons/VolumeLow.svg" && -f "$new/icons/VolumeLow.svg" ]] || fail "custom icon copied, not moved"
grep -q custom "$XDG_DATA_HOME/waybar-menus/bar-icons/VolumeLow.svg" || fail "custom icon used"
grep -q custom "$XDG_DATA_HOME/audio-control/bar-icons/VolumeLow.svg" || fail "old bar icon directory refreshed"

sed -i 's/palette=monokai/palette=github/' "$new/settings.ini"
"$work/bin/audio-control" export-bar-icons
grep -qx 'palette=github' "$new/settings.ini" || fail "the migration runs once"

status=0
"$work/bin/audio-control" nonsense 2>"$work/err" || status=$?
[[ $status == 2 ]] && grep -q '^Usage: audio-control popup' "$work/err" || fail "usage of the old name"
status=0
"$work/bin/waybar-menus" popup 2>"$work/err" || status=$?
[[ $status == 2 ]] && grep -q '^Usage: waybar-menus audio popup' "$work/err" || fail "a command without a module is rejected"
status=0
"$work/bin/waybar-menus" settings nonsense 2>"$work/err" || status=$?
[[ $status == 2 ]] && grep -q 'waybar-menus settings' "$work/err" || fail "an unknown settings tab is rejected"
echo "PASS"
