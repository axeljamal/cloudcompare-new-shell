#!/bin/sh
# Starts the locally built CloudCompare with the new interface.
# Classic interface: CC_CLASSIC_UI=1 ./run-new-shell.sh
R="$(cd "$(dirname "$0")" && pwd)"
export CC_SHADER_PATH="$R/.build/shaders" CC_PLUGIN_PATH="$R/.build/ccPlugins" CC_TRANSLATION_PATH="$R/.build/qCC/translations"
exec "$R/.build/qCC/CloudCompare.app/Contents/MacOS/CloudCompare" "$@"
