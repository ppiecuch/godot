#!/bin/bash
# Copy liblfx's layer-effect core (gdextensions submodule lfx) into
# vgamepaddesign/thirdparty/vgplfx, renamed to namespace vgplfx so it never
# clashes with the lfx submodule when both are built.
#
# Only src/core and the headers it needs are copied (no text/io/yaml).
# Run again after liblfx changes:  tools/sync_lfx.sh
set -e
cd "$(dirname "$0")/.."
SRC=../lfx/liblfx
DST=thirdparty/vgplfx

[ -d "$SRC/src/core" ] || { echo "no $SRC/src/core"; exit 1; }
rm -rf "$DST"
mkdir -p "$DST/include/vgplfx" "$DST/src"

for h in image.h style.h render.h text.h; do
	cp "$SRC/include/lfx/$h" "$DST/include/vgplfx/$h"
done
cp "$SRC"/src/core/*.cpp "$SRC"/src/core/*.h "$DST/src/"
cp "$SRC/NOTICE" "$DST/"
cp "$SRC"/third_party/LICENSE-* "$DST/"

# lfx -> vgplfx: namespace, qualified names and include paths
perl -pi -e 's/\bnamespace lfx\b/namespace vgplfx/g; s/\blfx::/vgplfx::/g; s#"lfx/#"vgplfx/#g' \
	"$DST"/include/vgplfx/*.h "$DST"/src/*.cpp "$DST"/src/*.h

HASH=$(cat "$SRC"/include/lfx/{image,style,render,text}.h "$SRC"/src/core/*.cpp "$SRC"/src/core/*.h | shasum -a 256 | cut -c1-16)
cat > "$DST/VERSIONS.txt" <<EOF
vgplfx: liblfx layer-effect core, copied by tools/sync_lfx.sh
  from:    modules/gdextensions/submodules/lfx/liblfx (src/core + include/lfx/{image,style,render,text}.h)
  liblfx:  $(head -3 "$SRC/VERSIONS.txt" | tail -2 | sed 's/^ *//' | tr '\n' ' ')
  content: sha256 $HASH (copied files, before renaming)
  date:    $(date -u +%Y-%m-%dT%H:%M:%SZ)
Do not edit these files here: change liblfx, then run tools/sync_lfx.sh.
Licences: NOTICE, LICENSE-photocraft-MIT, LICENSE-photosplice-MIT.
EOF
echo "synced $(ls "$DST"/src/*.cpp | wc -l | tr -d ' ') sources into $DST"
