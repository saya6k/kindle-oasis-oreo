#!/bin/bash
# Copy only this project's owned product, then apply its pinned AOSP changes.
set -euo pipefail
[[ "$(uname -s)" == Linux && "$(hostname)" == lima-duet ]] || exit 1
SRC=/home/builder/android-src
bash /mnt/port/tools/prepare-kernel-hardware.sh
DEST="$SRC/device/amazon/duet"
if [[ -e "$DEST" && ! -f "$DEST/.duet-owned-copy" ]]; then
  echo 'Refusing to overwrite a device tree not owned by this port.' >&2
  exit 1
fi
python3 /mnt/port/tools/fetch-prebuilts.py --check   # the fetched APKs, before anything is copied
mkdir -p "$DEST"
# Keep unchanged inputs stable; timestamp changed copies at synchronization so
# make never mistakes an older host mtime for source already compiled in VM.
rsync -ac --no-times --delete /mnt/port/device/amazon/duet/ "$DEST/"
touch "$DEST/.duet-owned-copy"
grep -v '^#' /mnt/port/patches/projects.txt | while read -r project series; do
  [[ -n "$project" ]] || continue
  python3 /mnt/port/tools/apply-patch-series.py "$SRC/$project" /mnt/port/patches/"$series"/*.patch
done
