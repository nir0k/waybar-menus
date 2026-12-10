#!/usr/bin/env bash
# Runs the autoswitch script against a fake pactl and checks when it changes the defaults.
set -euo pipefail

script="$(cd "$(dirname "$0")/../scripts" && pwd)/bluetooth_audio_autoswitch.sh"
work="$(mktemp -d)"
trap 'kill $(jobs -p) 2>/dev/null || true; rm -rf "$work"' EXIT
mkdir -p "$work/bin" "$work/run"
touch "$work/cards" "$work/sinks" "$work/sources" "$work/calls" "$work/events"

cat >"$work/bin/pactl" <<'FAKE'
#!/usr/bin/env bash
case "$1 ${2:-}" in
  "subscribe ") exec tail -n +1 -f "$FAKE/events" ;;
  "list short") [[ "$3" == sink-inputs ]] && echo "7 x" || cat "$FAKE/$3" ;;
  *) echo "$*" >>"$FAKE/calls" ;;
esac
FAKE
chmod +x "$work/bin/pactl"

# Starts the script under test in the background.
start() {
  FAKE="$work" XDG_RUNTIME_DIR="$work/run" PATH="$work/bin:$PATH" setsid bash "$script" &
  pid=$!
  sleep 0.5
}
# Sends one server event and lets the script handle it.
event() {
  echo "Event '$1' on $2 #1" >>"$work/events"
  sleep 0.5
}
# Fails unless the recorded calls equal the expected lines, then clears them.
expect() {
  local actual
  actual="$(cat "$work/calls")"
  if [[ "$actual" != "$2" ]]; then
    printf 'FAIL: %s\nexpected:\n%s\nactual:\n%s\n' "$1" "$2" "$actual" >&2
    exit 1
  fi
  : >"$work/calls"
}

connected="set-default-sink bluez_output.AA_BB.1
move-sink-input 7 bluez_output.AA_BB.1
set-default-source bluez_input.AA:BB"

start
expect "nothing without a headset" ""

echo "1 bluez_card.AA_BB x" >"$work/cards"
echo "2 bluez_output.AA_BB.1 x" >"$work/sinks"
echo "3 bluez_input.AA:BB x" >"$work/sources"
event new card
expect "connection switches output and input" "$connected"

event new sink
expect "a later event keeps the manual choice" ""

: >"$work/sinks"
event remove sink
echo "4 bluez_output.AA_BB.1 x" >"$work/sinks"
event new sink
expect "a profile switch is not a connection" ""

kill -- -"$pid"
sleep 0.3
start
expect "a restart does not switch again" ""

: >"$work/cards"
event remove card
echo "5 bluez_card.AA_BB x" >"$work/cards"
event new card
expect "reconnection switches again" "$connected"
kill -- -"$pid"
echo "PASS"
