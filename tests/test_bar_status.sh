#!/usr/bin/env bash
# Checks the JSON of the bar modules: severity classes, the colours of the built-in icons and the
# chosen language. Uses only commands that need neither a display nor a sound server.
set -euo pipefail

program="$(realpath "$1")"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
export HOME="$work/home" XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data" XDG_RUNTIME_DIR="$work/run"
export LANG=C.UTF-8 LC_ALL=C.UTF-8 LANGUAGE=
mkdir -p "$HOME" "$XDG_RUNTIME_DIR" "$XDG_CONFIG_HOME/waybar-menus"
chmod 700 "$XDG_RUNTIME_DIR"
settings="$XDG_CONFIG_HOME/waybar-menus/settings.ini"
icons="$XDG_DATA_HOME/waybar-menus/bar-icons"

# Prints a message and stops the test.
fail() {
  echo "FAIL: $1" >&2
  exit 1
}

# Prints the first line of a status module.
status() {
  { "$program" system status "$1" & echo $! >"$work/pid"; } | head -n 1
  kill "$(cat "$work/pid")" 2>/dev/null || true
}

# Writes the settings with the thresholds of memory and temperatures, and the language.
configure() {
  printf '[appearance]\nlanguage=%s\n[system]\nmemory-warning=%s\nmemory-critical=%s\ncpu-temperature-warning=0\ncpu-temperature-critical=110\ngpu-temperature-warning=0\ngpu-temperature-critical=110\n' "$1" "$2" "$3" >"$settings"
}

configure system 0 0
line="$(status memory)"
[[ $line == *'"critical"'* && $line != *'<span'* ]] || fail "critical memory: $line"
for name in Cpu GpuCard Memory HardDrive; do
  grep -q '#ffd000' "$icons/$name-warning.svg" || fail "warning icon $name"
  grep -q '#ff8a70' "$icons/$name-critical.svg" || fail "critical icon $name"
done
[[ ! -e "$icons/Temperature-warning.svg" ]] || fail "the temperature icon is not graded"

configure ru 0 100
line="$(status memory)"
[[ $line == *'"warning"'* && $line == *'Память'* ]] || fail "chosen language: $line"
configure en 0 100
line="$(status memory)"
[[ $line == *'Memory:'* ]] || fail "English: $line"

# Only where there is a sensor: each value is coloured and nothing has a background.
line="$(status temperature)"
if [[ $line == *'°C'* ]]; then
  [[ $line == *'foreground=\"#ffd000\" weight=\"bold\"'* && $line != *'background='* ]] || fail "temperature colours: $line"
fi
echo "PASS"
