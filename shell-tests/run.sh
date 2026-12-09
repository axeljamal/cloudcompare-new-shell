#!/bin/sh
# Runs the same scripted session in three builds and compares what happened:
#   original  the untouched 2.14.beta4 build (ORIG, default ../cloudcompare-orig)
#   classic   this fork with CC_CLASSIC_UI=1
#   shell     this fork with the new interface
# Each run gets its own empty settings folder, so they all start from the same
# state and the user's real CloudCompare settings are never touched.
#
# Usage: shell-tests/run.sh [steps file]      (needs pixi on PATH or in ~/.pixi/bin)
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(dirname "$HERE")"
ORIG="${ORIG:-$(dirname "$ROOT")/cloudcompare-orig}"
STEPS="${1:-$HERE/steps.txt}"
OUT="$HERE/out"
PATH="$HOME/.pixi/bin:$PATH"
mkdir -p "$OUT"

(cd "$ROOT" && pixi run -e build sh -c "cmake -GNinja -S '$HERE' -B '$OUT/build' -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=\$CONDA_PREFIX >/dev/null && cmake --build '$OUT/build'" | tail -1) || exit 2

one() { # name, build root, extra environment
	name="$1"; root="$2"; shift 2
	rm -rf "$OUT/home-$name" "$OUT/$name.json"; mkdir -p "$OUT/home-$name"
	cp "$ROOT/samples/hill.bin" "$OUT/home-$name/hill.bin"
	env "$@" CFFIXED_USER_HOME="$OUT/home-$name" \
		CC_SHADER_PATH="$root/.build/shaders" CC_PLUGIN_PATH="$root/.build/ccPlugins" CC_TRANSLATION_PATH="$root/.build/qCC/translations" \
		DYLD_INSERT_LIBRARIES="$OUT/build/libccparity.dylib" CC_PARITY_OUT="$OUT/$name.json" CC_PARITY_SCRIPT="$STEPS" \
		"$root/.build/qCC/CloudCompare.app/Contents/MacOS/CloudCompare" "$OUT/home-$name/hill.bin" > "$OUT/$name.log" 2>&1 &
	pid=$!
	# bring it to the front: commands tied to the active 3D view are greyed out in the background
	( sleep 2; osascript -e "tell application \"System Events\" to set frontmost of (first process whose unix id is $pid) to true" >/dev/null 2>&1 ) &
	( sleep "${TIMEOUT:-300}"; kill -9 $pid 2>/dev/null ) & watchdog=$!
	wait $pid 2>/dev/null; kill $watchdog 2>/dev/null
	[ -s "$OUT/$name.json" ] && echo "$name: done" || echo "$name: NO RESULT (see $OUT/$name.log)"
}

batch() { # name, build root: the processing core, without the interface
	name="$1"; root="$2"
	rm -rf "$OUT/batch-$name"; mkdir -p "$OUT/batch-$name"; cp "$ROOT/samples/hill.bin" "$OUT/batch-$name/hill.bin"
	bin="$root/.build/qCC/CloudCompare.app/Contents/MacOS/CloudCompare"
	in="$OUT/batch-$name/hill.bin"
	for job in "-SS SPATIAL 2.0" "-SS OCTREE 6" "-OCTREE_NORMALS 4.0" "-SOR 6 1.0" "-COORD_TO_SF X" "-DELAUNAY -BEST_FIT" "-CURV MEAN 4.0" "-DENSITY 4.0" "-ROUGH 4.0" "-EXTRACT_CC 6 100" "-CROP -20:-20:100:20:20:200"; do
		tag=$(echo "$job" | tr -c 'A-Za-z0-9\n' '_')
		mkdir -p "$OUT/batch-$name/$tag"; cp "$in" "$OUT/batch-$name/$tag/in.bin"
		env CFFIXED_USER_HOME="$OUT/home-batch-$name" CC_PLUGIN_PATH="$root/.build/ccPlugins" \
			"$bin" -SILENT -NO_TIMESTAMP -C_EXPORT_FMT ASC -PREC 6 -M_EXPORT_FMT OBJ -AUTO_SAVE OFF -O "$OUT/batch-$name/$tag/in.bin" $job -SAVE_CLOUDS -SAVE_MESHES >> "$OUT/batch-$name.log" 2>&1
		for f in "$OUT/batch-$name/$tag"/*; do [ "$(basename "$f")" = in.bin ] || mv "$f" "$OUT/batch-$name/${tag}__$(basename "$f")"; done
		rm -rf "$OUT/batch-$name/$tag"
	done
	echo "command line $name: $(ls "$OUT/batch-$name" | grep -vc '^hill.bin$') result files"
}
mkdir -p "$OUT/home-batch-original" "$OUT/home-batch-fork"
if [ -x "$ORIG/.build/qCC/CloudCompare.app/Contents/MacOS/CloudCompare" ]; then batch original "$ORIG"; batch fork "$ROOT"; fi
[ -n "$BATCH_ONLY" ] && { python3 "$HERE/compare.py" "$OUT"; exit $?; }

[ -x "$ORIG/.build/qCC/CloudCompare.app/Contents/MacOS/CloudCompare" ] && one original "$ORIG" || echo "original: not built at $ORIG"
one classic "$ROOT" CC_CLASSIC_UI=1
one shell "$ROOT"

python3 "$HERE/compare.py" "$OUT"
