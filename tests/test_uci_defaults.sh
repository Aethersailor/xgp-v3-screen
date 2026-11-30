#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
set -eu
migration=$1
test_dir=$(mktemp -d)
trap 'rm -f "$test_dir/config/xgp_screen"; rmdir "$test_dir/config" "$test_dir"' EXIT
mkdir "$test_dir/config"
cat > "$test_dir/config/xgp_screen" <<'CONFIG'
config screen main
    option enabled '0'
config page system_info
    option enabled '0'
    option order '21'
CONFIG

# Inject failures at the command boundary. The real UCI binary handles all data.
uci() {
    case " $* " in *" ${fail_command:-__none__} "*) return 1 ;; esac
    command uci -c "$test_dir/config" "$@"
}

fail_command='set xgp_screen.network_info.delay=5000'
if (. "$migration"); then
    echo "A failed write must make the migration fail" >&2
    exit 1
fi
fail_command='commit xgp_screen'
if (. "$migration"); then
    echo "A failed commit must make the migration fail" >&2
    exit 1
fi

unset fail_command
(. "$migration")
[ "$(uci get xgp_screen.main.enabled)" = 0 ]
[ "$(uci get xgp_screen.system_info.enabled)" = 0 ]
[ "$(uci get xgp_screen.network_info.delay)" = 5000 ]
[ "$(uci get xgp_screen.temperature.order)" = 22 ]
(. "$migration")
[ "$(uci get xgp_screen.temperature.order)" = 22 ]
