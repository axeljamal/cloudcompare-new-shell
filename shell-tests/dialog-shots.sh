#!/bin/sh
# Saves a picture of each dialog listed in dialogs.txt (name|action|select count|input[|tab[|accept]]);
# 'accept' = accept the first dialog (the "choose role" question) to reach the one behind it.
# Usage: shell-tests/dialog-shots.sh <classic|shell|shell-plain> <light|dark> <out dir>
#   classic      this fork with CC_CLASSIC_UI=1
#   shell        the new interface
#   shell-plain  the new interface without the dialog tidy-up (CC_SHELL_NO_TIDY=1): the "before" pictures
# ONLY=<name> takes that one picture. Exit code 1 if a picture is missing.
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(dirname "$HERE")"
MODE="$1"; THEME="$2"; OUT="$3"
[ -n "$OUT" ] || { echo "usage: $0 <classic|shell|shell-plain> <light|dark> <out dir>"; exit 2; }
case "$OUT" in /*) ;; *) OUT="$PWD/$OUT";; esac
mkdir -p "$OUT"
BIN="$ROOT/.build/qCC/CloudCompare.app/Contents/MacOS/CloudCompare"
export CC_SHADER_PATH="$ROOT/.build/shaders" CC_PLUGIN_PATH="$ROOT/.build/ccPlugins" CC_TRANSLATION_PATH="$ROOT/.build/qCC/translations"
case "$MODE" in
	classic) export CC_CLASSIC_UI=1;;
	shell-plain) export CC_SHELL_NO_TIDY=1;;
	shell) ;;
	*) echo "unknown mode $MODE"; exit 2;;
esac
export CC_SHELL_THEME="$THEME"
TEXT="$HERE/out/hill.asc"
missing=0
while IFS='|' read -r name action count input tab accept; do
	case "$name" in ''|'#'*) continue;; esac
	[ -z "$ONLY" ] || [ "$ONLY" = "$name" ] || continue
	rm -f "$OUT/$name.png"
	files="$ROOT/samples/hill.bin"
	[ "$count" = 2 ] && files="$files $ROOT/samples/hill.bin"
	[ "$input" = text ] && files="$TEXT"
	( [ "$count" != 0 ] && export CC_SHELL_SHOT_SELECT="$count"
	  [ -n "$action" ] && export CC_SHELL_SHOT_ACTION="$action"
	  [ -n "$tab" ] && export CC_SHELL_SHOT_DIALOG_TAB="$tab"
	  [ -n "$accept" ] && export CC_SHELL_SHOT_ACCEPT=1 CC_SHELL_SHOT_DELAY=6000
	  CC_SHELL_SHOT="$OUT/$name.png" exec "$BIN" $files >/dev/null 2>&1 ) &
	pid=$!
	# bring it to the front: an inactive window is drawn differently (focus ring, default button), so pictures would not be repeatable
	( for wait in 1.5 1.5 2 2; do sleep $wait; osascript -e "tell application \"System Events\" to set frontmost of (first process whose unix id is $pid) to true" >/dev/null 2>&1; done ) &
	( sleep 40; kill -9 $pid 2>/dev/null ) & watchdog=$!
	{ wait $pid; kill $watchdog; wait $watchdog; } 2>/dev/null
	[ -s "$OUT/$name.png" ] || { echo "missing: $name"; missing=1; }
done < "$HERE/dialogs.txt"
exit $missing
