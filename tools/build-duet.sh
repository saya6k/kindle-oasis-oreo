#!/bin/bash
# SPDX-License-Identifier: Apache-2.0
# Builds the Kindle Oasis 1 (duet) entry in the build VM, as the owner's builds were made
# (koa1-dev*): the duet kernel, the AOSP system, the export, the installer payload with a
# 1.75 GiB data image, the installer screens and the Readom.sh entry.
# Usage (in the VM, as builder): build-duet.sh VERSION [user]
#   VERSION  the build number shown in Settings (ro.build.display.id), e.g. koa1-dev38
#   user     a release build (no su, adb off by default), signed with the keys in
#            /release-keys as the chroot sees it (tools/make-release-keys.sh)
set -euo pipefail
V=${1:?version, e.g. koa1-dev38}
variant=${2:-userdebug}
cd /home/builder
export PW3_KERNEL_MODEL=duet
bash /mnt/port/tools/build-kernel.sh android-core > /mnt/build-share/logs/full-kernel.out 2>&1 || { tail -20 /mnt/build-share/logs/full-kernel.out; exit 1; }
echo kernel-ok
if [[ $variant == user ]]; then
  PW3_BUILD_VERSION=$V PW3_BUILD_VARIANT=user PW3_RELEASE_KEY_DIR=/release-keys PW3_AOSP_INSTALLCLEAN=1 \
    bash /mnt/port/tools/run-aosp-build-job.sh > /mnt/build-share/logs/full-aosp.out 2>&1 || { tail -20 /mnt/build-share/logs/aosp-system-build.log; exit 1; }
else
  PW3_BUILD_VERSION=$V PW3_AOSP_INSTALLCLEAN=1 \
    bash /mnt/port/tools/run-aosp-build-job.sh > /mnt/build-share/logs/full-aosp.out 2>&1 || { tail -20 /mnt/build-share/logs/aosp-system-build.log; exit 1; }
fi
echo aosp-ok
B=/mnt/build-share; S=/home/builder/android-src
rm -rf $B/export-$V $B/payload-$V $B/screens-$V $B/entry-$V
python3 /mnt/port/tools/export-aosp-images.py --output $B/export-$V > $B/logs/rel-export.log 2>&1 || { tail -20 $B/logs/rel-export.log; exit 1; }
sudo python3 /mnt/port/tools/inspect-system-image.py --image $B/export-$V/system.raw.img --output $B/export-$V/filesystem-inspection.json > $B/logs/rel-inspect.log 2>&1
python3 /mnt/port/installer/build_payload.py --export $B/export-$V --data-format 1 --data-bytes 1879048192 --version $V --output $B/payload-$V > $B/logs/rel-payload.log 2>&1 || { tail -20 $B/logs/rel-payload.log; exit 1; }
python3 /mnt/port/installer/screens/render_screens.py --manifest $B/payload-$V/manifest.json --profile /mnt/port/boot/profiles/duet-5.16.2.1.1.json \
  --cjk-font $S/external/noto-fonts/cjk/NotoSansCJK-Regular.ttc --latin-font $S/external/roboto-fonts/Roboto-Regular.ttf \
  --latin-title-font $S/external/roboto-fonts/Roboto-Medium.ttf --output $B/screens-$V > $B/logs/rel-screens.log 2>&1 || { tail -20 $B/logs/rel-screens.log; exit 1; }
# The entry has no update address of its own: a .invalid host, so it never fetches anything.
python3 /mnt/port/boot/build_entry.py --export $B/export-$V --kernel $B/android-core-kernel-duet \
  --system-path android/system.img --data android/data.img:1879048192 --name Readom.sh --title Readom \
  --installer $B/payload-$V --screens $B/screens-$V --release-url https://koa1-local.invalid/readom/$V \
  --ca-bundle $B/third-party/ca-bundle-2026-09-25/cacert-2026-09-25.pem --zstd-archive $B/third-party/zstd-1.5.6/zstd-1.5.6.tar.gz \
  --output $B/entry-$V > $B/logs/rel-entry.log 2>&1 || { grep -v "^  " $B/logs/rel-entry.log | tail -15; exit 1; }
echo entry-ok
ls -la $B/entry-$V/launcher/Readom.sh $B/payload-$V/
