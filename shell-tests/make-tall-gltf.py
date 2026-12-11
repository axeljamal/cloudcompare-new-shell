"""Writes a glTF of a 0.2 x 2.0 x 0.1 box, standing up the glTF way (Y up, front facing +Z).

Usage: python3 make-tall-gltf.py out.gltf
"""
import base64
import json
import struct
import sys

x, y, z = 0.1, 2.0, 0.05
v = [(-x, 0, -z), (x, 0, -z), (x, y, -z), (-x, y, -z), (-x, 0, z), (x, 0, z), (x, y, z), (-x, y, z)]
f = [0, 1, 2, 0, 2, 3, 4, 6, 5, 4, 7, 6, 0, 4, 5, 0, 5, 1, 3, 2, 6, 3, 6, 7, 0, 3, 7, 0, 7, 4, 1, 5, 6, 1, 6, 2]
pos = b"".join(struct.pack("<3f", *p) for p in v)
idx = struct.pack(f"<{len(f)}H", *f)
buf = pos + idx
gltf = {
    "asset": {"version": "2.0"},
    "scene": 0,
    "scenes": [{"nodes": [0]}],
    "nodes": [{"mesh": 0, "name": "tall"}],
    "meshes": [{"primitives": [{"attributes": {"POSITION": 0}, "indices": 1}]}],
    "buffers": [{"byteLength": len(buf), "uri": "data:application/octet-stream;base64," + base64.b64encode(buf).decode()}],
    "bufferViews": [
        {"buffer": 0, "byteOffset": 0, "byteLength": len(pos)},
        {"buffer": 0, "byteOffset": len(pos), "byteLength": len(idx)},
    ],
    "accessors": [
        {"bufferView": 0, "componentType": 5126, "count": 8, "type": "VEC3", "min": [-x, 0, -z], "max": [x, y, z]},
        {"bufferView": 1, "componentType": 5123, "count": len(f), "type": "SCALAR"},
    ],
}
with open(sys.argv[1], "w") as out:
    json.dump(gltf, out)
