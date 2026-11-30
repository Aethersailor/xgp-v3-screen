#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
. "$1"
dir=$(mktemp -d)
trap 'rm -f "$dir/brightness" "$dir/xgp-lcd" "$dir/bind-panel.sh" "$dir/params" "$dir/bound"; rmdir "$dir"' EXIT

PROG="$dir/zz_xgp_screen"
LEGACY_INIT="$dir/xgp-lcd"
BACKLIGHT="$dir/brightness"
export dir legacy_enabled=0
board=nlnet,xiguapi-v3
display=0
legacy_running=0
uci() { printf '%s\n' "$display"; }
board_name() { printf '%s\n' "$board"; }
procd_running() { [ "$1" = xgp-lcd ] && [ "$legacy_running" -eq 1 ]; }
procd_open_instance() { :; }
procd_close_instance() { :; }
procd_set_param() { printf '%s\n' "$*" >> "$dir/params"; }

cat > "$dir/bind-panel.sh" <<'SCRIPT'
#!/bin/sh
touch "$dir/bound"
SCRIPT
chmod +x "$dir/bind-panel.sh"

echo 255 > "$BACKLIGHT"
start_service
[ "$(cat "$BACKLIGHT")" -eq 0 ] && [ ! -e "$dir/bound" ] || exit 1

echo 255 > "$BACKLIGHT"
board=other,board
start_service
[ "$(cat "$BACKLIGHT")" -eq 255 ] || exit 1
board=nlnet,xiguapi-v3

cat > "$LEGACY_INIT" <<'SCRIPT'
#!/bin/sh
[ "$1" = enabled ] && [ "$legacy_enabled" -eq 1 ]
SCRIPT
chmod +x "$LEGACY_INIT"
legacy_enabled=1
start_service
[ "$(cat "$BACKLIGHT")" -eq 255 ] || exit 1
legacy_enabled=0
legacy_running=1
start_service
[ "$(cat "$BACKLIGHT")" -eq 255 ] && [ ! -e "$dir/bound" ] || exit 1

legacy_running=0
display=1
start_service
[ -e "$dir/bound" ]
grep -Fxq "command $PROG" "$dir/params"
grep -Fxq "file $PROG" "$dir/params"
