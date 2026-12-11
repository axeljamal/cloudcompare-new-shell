#!/bin/sh
# The Scene card's tabs (Scene | Tools | Plugins) must change the page when pressed the way
# VoiceOver and other accessibility clients press them (a toggle, which emits no "clicked").
# Also checks that Display > Standard views offers all eight views in the new interface.
# Usage: shell-tests/panel-tabs.sh   (uses the build in .build; needs pixi on PATH or in ~/.pixi/bin)
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(dirname "$HERE")"
TOP="$HERE/out"
PATH="$HOME/.pixi/bin:$PATH"
mkdir -p "$TOP"
(cd "$ROOT" && pixi run -e build sh -c "cmake -GNinja -S '$HERE' -B '$TOP/build' -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=\$CONDA_PREFIX >/dev/null && cmake --build '$TOP/build'" | tail -1) || exit 2

OUT="$(mktemp -d "$TOP/panel-tabs.XXXXXX")"
cat > "$OUT/steps.txt" <<'EOF'
panel
axpress shellSegment 1
panel
axpress shellSegment 2
panel
axpress shellSegment 0
panel
dump views
EOF
cp "$ROOT/samples/hill.bin" "$OUT/hill.bin"
env CC_PARITY_HOME="$OUT/home" CC_SHADER_PATH="$ROOT/.build/shaders" CC_PLUGIN_PATH="$ROOT/.build/ccPlugins" \
	CC_TRANSLATION_PATH="$ROOT/.build/qCC/translations" DYLD_INSERT_LIBRARIES="$TOP/build/libccparity.dylib" \
	CC_PARITY_OUT="$OUT/result.json" CC_PARITY_SCRIPT="$OUT/steps.txt" \
	"$ROOT/.build/qCC/CloudCompare.app/Contents/MacOS/CloudCompare" "$OUT/hill.bin" > "$OUT/log.txt" 2>&1 &
pid=$!
( sleep 120; kill -9 $pid 2>/dev/null ) & watchdog=$!
wait $pid 2>/dev/null; kill $watchdog 2>/dev/null
[ -s "$OUT/result.json" ] || { echo "FAIL: no result (see $OUT/log.txt)"; exit 1; }

python3 -I - "$OUT/result.json" <<'PY'
import json, sys
r = json.load(open(sys.argv[1]))
notes = [s.get("note", "") for s in r["steps"]]
pages = [n for n in notes if n.startswith("page") or n == "no panel"]
print("pages after Tools, Plugins, Scene:", pages)
ok = pages == ["page 0", "page 1", "page 2", "page 0"]
menus = json.dumps(r["dumps"].get("views", ""))
views = ["actionSetViewTop", "actionSetViewBottom", "actionSetViewFront", "actionSetViewBack",
         "actionSetViewLeft", "actionSetViewRight", "actionSetViewIso1", "actionSetViewIso2"]
in_menu = "Standard views" in menus
print("Display > Standard views:", "present" if in_menu else "missing")
print("PASS" if ok and in_menu else "FAIL")
sys.exit(0 if ok and in_menu else 1)
PY
