#!/bin/sh
# Classic mode must look exactly as before stage 3: retakes the classic pictures and compares them
# byte for byte with shell-tests/out/dialogs/classic-before (ascii-open aside, see dialogs.txt).
HERE="$(cd "$(dirname "$0")" && pwd)"; D="$HERE/out/dialogs"; status=0
"$HERE/dialog-shots.sh" classic light "$D/classic-now" || status=1
for f in "$D"/classic-before/*.png; do
	n="$(basename "$f")"; [ "$n" = ascii-open.png ] && continue
	cmp -s "$f" "$D/classic-now/$n" || { echo "classic differs: $n"; status=1; }
done
[ $status = 0 ] && echo "classic unchanged"; exit $status
