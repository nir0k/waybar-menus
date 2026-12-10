#!/usr/bin/env bash
# Makes a Bluetooth headset the default output and input once, when it connects.
# A choice made afterwards is kept. A headset counts as connected while its card exists,
# so switching between the music and headset profiles is not a new connection.
set -euo pipefail

runtime="${XDG_RUNTIME_DIR:-/tmp}"
exec 9>"$runtime/bluetooth-audio-autoswitch.lock"
flock -n 9 || exit 0

# Cards already handled in this login session; survives a restart of the script.
state_file="$runtime/bluetooth-audio-autoswitch.cards"
# How long to wait for the devices of a newly connected card, in seconds.
wait_limit=15

declare -A pending_sink=() pending_source=()

# Prints the first sink or source of the headset. $1 is "sinks" or "sources",
# $2 the node prefix, $3 the headset address with underscores.
find_node() {
  pactl list short "$1" 2>/dev/null | awk -v prefix="$2" -v address="$3" '
    { name = $2; key = name; gsub(/:/, "_", key) }
    index(key, prefix "." address) == 1 && name !~ /\.monitor$/ { print name; exit }'
}

# Records newly connected headsets and applies the pending defaults.
update() {
  local cards card address node input
  cards="$(pactl list short cards 2>/dev/null)" || return 0
  cards="$(awk '$2 ~ /^bluez_card\./ { print $2 }' <<<"$cards")"

  for card in $cards; do
    if ! grep -qxF "$card" "$state_file" 2>/dev/null; then
      pending_sink[$card]=$((SECONDS + wait_limit))
      pending_source[$card]=$((SECONDS + wait_limit))
    fi
  done
  printf '%s\n' $cards >"$state_file"

  for card in "${!pending_sink[@]}"; do
    address="${card#bluez_card.}"
    node="$(find_node sinks bluez_output "$address")"
    if [[ -n "$node" ]] && pactl set-default-sink "$node"; then
      # Playing streams may be tied to the previous output; move them once.
      while read -r input _; do
        pactl move-sink-input "$input" "$node" 2>/dev/null || true
      done < <(pactl list short sink-inputs 2>/dev/null)
      unset "pending_sink[$card]"
    elif ((SECONDS > pending_sink[$card])); then
      unset "pending_sink[$card]"
    fi
  done

  for card in "${!pending_source[@]}"; do
    address="${card#bluez_card.}"
    node="$(find_node sources bluez_input "$address")"
    if [[ -n "$node" ]] && pactl set-default-source "$node"; then
      unset "pending_source[$card]"
    elif ((SECONDS > pending_source[$card])); then
      unset "pending_source[$card]"
    fi
  done
}

# Subscribe before the first update so that no event falls between them.
exec 3< <(exec pactl subscribe 9>&- 2>/dev/null)
update

while read -r event <&3; do
  case "$event" in
    *"'new' on card "* | *"'remove' on card "* | *"'new' on sink "* | *"'new' on source "*)
      update
      ;;
  esac
done
