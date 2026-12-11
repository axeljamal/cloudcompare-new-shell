#!/bin/sh
# glTF files are Y-up (front facing +Z); CloudCompare is Z-up and its Front view looks along +Y.
# A box standing up in glTF must load standing up along Z, its front facing -Y (towards the Front view).
# The fix lives in the MeshIO submodule (upstream repo): apply patches/MeshIO-z-up.patch there
#   git -C plugins/core/IO/MeshIO apply ../../../../patches/MeshIO-z-up.patch
# Usage: shell-tests/meshio-up.sh   (uses the build in .build)
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(dirname "$HERE")"
mkdir -p "$HERE/out"
OUT="$(mktemp -d "$HERE/out/meshio-up.XXXXXX")"
python3 -I "$HERE/make-tall-gltf.py" "$OUT/tall.gltf"
CC_PLUGIN_PATH="$ROOT/.build/ccPlugins" "$ROOT/.build/qCC/CloudCompare.app/Contents/MacOS/CloudCompare" \
	-SILENT -NO_TIMESTAMP -AUTO_SAVE OFF -O "$OUT/tall.gltf" -M_EXPORT_FMT PLY -PLY_EXPORT_FMT ASCII -SAVE_MESHES FILE "$OUT/tall.ply" > "$OUT/log.txt" 2>&1
[ -s "$OUT/tall.ply" ] || { echo "FAIL: nothing saved (see $OUT/log.txt)"; exit 1; }
python3 -I - "$OUT/tall.ply" <<'PY'
import sys
lines = open(sys.argv[1]).read().splitlines()
n = int(next(l for l in lines if l.startswith("element vertex")).split()[2])
start = lines.index("end_header") + 1
pts = [tuple(map(float, l.split()[:3])) for l in lines[start:start + n]]
lo = [min(p[i] for p in pts) for i in range(3)]
hi = [max(p[i] for p in pts) for i in range(3)]
print("min", [round(v, 3) for v in lo], "max", [round(v, 3) for v in hi])
# 2 m tall along Z from 0, 0.1 m deep along Y; the box's front (glTF +Z, max 0.05) must end up at -Y
ok = abs(hi[2] - 2.0) < 1e-3 and abs(lo[2]) < 1e-3 and abs(lo[1] + 0.05) < 1e-3 and abs(hi[1] - 0.05) < 1e-3
print("PASS: stands along Z" if ok else "FAIL: not standing along Z")
sys.exit(0 if ok else 1)
PY
