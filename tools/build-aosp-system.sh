#!/bin/bash
# Build file images only. No USB commands, flashing, or partition operations.
set -euo pipefail
[[ "$(uname -s)" == Linux && "$(hostname)" == lima-duet ]] || exit 1
# Options come from the environment only. An argument of 1 once meant installclean and is now
# ignored silently by everything below; V49's first build lost its installclean that way.
(( $# == 0 )) || { echo 'No arguments: set DUET_AOSP_INSTALLCLEAN, DUET_BUILD_VARIANT, DUET_RELEASE_KEY_DIR.' >&2; exit 2; }
duet_installclean=${DUET_AOSP_INSTALLCLEAN:-0}
[[ "$duet_installclean" == 0 || "$duet_installclean" == 1 ]] || exit 2
# userdebug: test images. user: release images (readom:docs/design/release-build.md), signed with
# the keys in DUET_RELEASE_KEY_DIR, a path inside the build chroot (duet.mk refuses a user build
# without them). Each variant keeps its own output tree: the one built last is out/, the other
# out-<variant>, swapped by renaming; the first build of a variant starts from a copy of the
# other's tree, so that it rebuilds only what the variant changes.
duet_variant=${DUET_BUILD_VARIANT:-userdebug}
[[ "$duet_variant" == user || "$duet_variant" == userdebug ]] || exit 2
duet_keys=${DUET_RELEASE_KEY_DIR:-}
# Two things the signing keys must not be, checked here rather than left to
# whoever sets the variable.
#
# Not inside this repository's working tree: a key that lives there is kept out
# of a commit by .gitignore alone, and a filter is a weaker protection than a
# location -- `git add -f`, an archive of the tree, or a copy of the directory
# all take it along. They live outside the tree and are mounted in.
#
# Not AOSP's own testkey: its private half is published with AOSP, so an image
# signed with it is one anybody can replace. The build does not notice, because
# as far as it is concerned the key is valid.
# The variable names a path as the chroot sees it, where /port is this
# repository and /build-share is the shared directory; from out here the same
# files are under /srv/aosp-x86.
# First, because everything below reads through the chroot. Its bind mounts do
# not survive a VM restart, and a chroot without them answers the key check with
# "no releasekey.pk8 in /release-keys" -- which sends the reader after the keys,
# which are where they always were (PW3 Android, 2026-10-28, one build lost to
# it). The later check of the same mount point guarded only the builds that pass
# no keys at all.
mountpoint -q /srv/aosp-x86/src || {
  echo 'The chroot is not provisioned: run tools/provision-aosp-chroot.sh first.' >&2
  echo 'Its bind mounts (/src, /port, /build-share, /release-keys) are gone after' >&2
  echo 'every VM restart.' >&2; exit 1; }
if [[ -n "$duet_keys" ]]; then
  case "$duet_keys/" in
    /port/*|/build-share/*)
      echo "DUET_RELEASE_KEY_DIR is $duet_keys, which is inside the source tree or the" >&2
      echo 'shared build directory. Keep the keys outside both and mount them in' >&2
      echo '(readom:docs/design/release-build.md).' >&2; exit 2 ;;
    /*) ;;
    *) echo 'DUET_RELEASE_KEY_DIR: an absolute path as the chroot sees it' >&2; exit 2 ;;
  esac
  duet_keys_here=/srv/aosp-x86$duet_keys
  for duet_key in releasekey platform shared media; do
    [[ -f "$duet_keys_here/$duet_key.pk8" ]] ||
      { echo "DUET_RELEASE_KEY_DIR: no $duet_key.pk8 in $duet_keys" >&2; exit 2; }
  done
  if cmp -s "$duet_keys_here/releasekey.pk8" \
            /srv/aosp-x86/src/build/target/product/security/testkey.pk8; then
    echo "DUET_RELEASE_KEY_DIR holds AOSP's published testkey. Its private half is" >&2
    echo 'public, so anybody could sign a replacement for this image.' >&2; exit 2
  fi
fi
# The moment the build stamps into ro.build.date.utc and the fingerprint built
# from it. Fixed here rather than left to the build so that the receipt can say
# which value the image carries, and so that a rebuild can be given the same
# one: the files in the image are then the same files.
#
# It does not make system.img byte-for-byte reproducible, and this comment used
# to say it did. The claim was that build_image.py hands the value to
# make_ext4fs -T; building twice with one value disproved it (readom:docs/open-items.md
# section 12). The plain systemimage path passes neither -T nor -U, so
# make_ext4fs writes the time of the run into the inodes and derives the UUID
# itself. What a published image is checked against is the per-file sha256
# manifest, not the container's hash.
#
# It is not fixed to a constant either: the fingerprint it feeds has to differ
# between releases, or PackageManager does not treat a new image as a system
# update (see the comment on BUILD_NUMBER below).
duet_datetime=${DUET_BUILD_DATETIME:-$(date +%s)}
[[ "$duet_datetime" =~ ^[0-9]{9,11}$ ]] || { echo 'DUET_BUILD_DATETIME: seconds since the epoch' >&2; exit 2; }
# The one string in the system a reader can read out when they report a problem:
# Settings > About tablet > Build number, which is ro.build.display.id. Without
# it AOSP writes "$(BUILD_ID) $(BUILD_VERSION_TAGS)" there, which on this port
# is "OC dev-keys" and names no release (readom:docs/open-items.md section 51). It is
# separate from BUILD_ID and from the fingerprint, so it changes neither the
# boot image nor whether PackageManager treats a boot as a system update; the
# only file it reaches is build.prop. Given here rather than left to the build
# so that the receipt can say which release the image calls itself.
duet_version=${DUET_BUILD_VERSION:-}
[[ -z "$duet_version" || "$duet_version" =~ ^[A-Za-z0-9][A-Za-z0-9\ ._-]{0,30}$ ]] \
  || { echo 'DUET_BUILD_VERSION: letters, digits, space, dot, dash, underscore' >&2; exit 2; }
mkdir -p /home/builder/duet-build
exec 9>/home/builder/duet-build/aosp-build.lock
flock -n 9 || { echo 'Another AOSP build is active; source copy was not changed.' >&2; exit 1; }
bash /mnt/port/tools/provision-native-jack.sh
bash /mnt/port/tools/provision-native-clang.sh
bash /mnt/port/tools/prepare-aosp-device.sh
src=/home/builder/android-src
# out/.duet-variant names the variant a tree belongs to; trees from before it were userdebug.
# A freshly synchronized tree has no out/ yet.
mkdir -p "$src/out"
[[ -f "$src/out/.duet-variant" ]] || echo userdebug > "$src/out/.duet-variant"
current=$(cat "$src/out/.duet-variant")
if [[ "$duet_variant" != "$current" ]]; then
  [[ ! -e "$src/out-$current" ]] || { echo "out-$current exists; output trees are inconsistent" >&2; exit 1; }
  if [[ -d "$src/out-$duet_variant" ]]; then
    mv "$src/out" "$src/out-$current"
    mv "$src/out-$duet_variant" "$src/out"
  else
    cp -a "$src/out" "$src/out-$current"
    echo "$duet_variant" > "$src/out/.duet-variant"
  fi
fi
# A module that stops being installed leaves its file in the staged tree, and
# the image carries it (V49: etc/init/wifi-events.rc, deleted from this project
# a day earlier, whose 25 init commands all failed at every boot). installclean
# is the supported answer, and nothing made anyone pass it.
#
# There is no list in the tree of what the product means to install, so this
# cannot be checked after the fact: out/target/product/duet/installed-files.txt
# is made by walking the staged directory ($(FILESLIST) $(TARGET_OUT), core
# Makefile line 1370), so it describes what is there, stale files included.
# What can be checked is the cause: the makefiles that decide the package list
# are stamped after a build that cleared the staged tree, and a later build
# that finds them different and was not asked to clear it stops here rather
# than packaging whatever is left over.
#
# Two directories, hashed with their paths, over the copies this build will
# actually read:
#   - device/amazon/duet, rsynced out of this repository by
#     prepare-aosp-device.sh;
#   - vendor/amazon/duet-hardware, generated by prepare-kernel-hardware.sh. Its
#     duet-usb-component.mk is inherited by duet.mk (line 407) and its
#     PRODUCT_COPY_FILES decide which init files are installed, so changing
#     export_component.py's list changes the install set without touching a
#     single device makefile.
#
# Three things this had wrong, all of which let a stale file through:
#   - it hashed /mnt/port, the host tree, although the build reads the copy.
#     Nothing stops the host tree from being edited between the copy and this
#     line, so the stamp could describe a configuration this build never
#     staged, and the next build would then find it unchanged;
#   - it concatenated contents only, so renaming a makefile -- which is what
#     decides whether AOSP finds a module at all -- left the fingerprint
#     identical, as did adding an empty one;
#   - it missed the generated component above.
#
# What this still does not cover: a package list that changes because an
# inherited AOSP makefile changed. That happens with tools/sync-aosp.sh, which
# replaces the source tree, and the first build after it is against a tree this
# stamp does not describe either -- it is written only by a clearing build.
duet_config_stamp="$src/out/.duet-package-config"
for duet_dir in device/amazon/duet vendor/amazon/duet-hardware; do
  [[ -d "$src/$duet_dir" ]] || { echo "$src/$duet_dir is missing; the device synchronization did not run" >&2; exit 1; }
done
duet_config_now=$(cd "$src" && find device/amazon/duet vendor/amazon/duet-hardware \
                 -name '*.mk' -print0 | sort -z | xargs -0 sha256sum \
                 | sha256sum | cut -d' ' -f1)
if [[ "$duet_installclean" == 1 ]]; then
  # The stamp describes the staged tree, and this build is about to change it.
  # Taking it away first means a build that fails part way through -- or is
  # killed -- leaves no stamp claiming the tree still matches the configuration
  # it was staged from. Reverting the sources and building again without
  # installclean then stops below instead of packaging what the failed build
  # had already staged.
  rm -f "$duet_config_stamp"
elif [[ ! -f "$duet_config_stamp" ]]; then
  echo "No record of the package list this output tree was staged from." >&2
  echo "Build once with DUET_AOSP_INSTALLCLEAN=1; after that this is checked." >&2
  exit 3
elif [[ "$(cat "$duet_config_stamp")" != "$duet_config_now" ]]; then
  echo "The product makefiles changed since the staged tree was cleared." >&2
  echo "A module that no longer installs would leave its file behind and the" >&2
  echo "image would carry it. Build with DUET_AOSP_INSTALLCLEAN=1." >&2
  exit 3
fi
sudo chroot /srv/aosp-x86 /usr/sbin/runuser -u builder -- /bin/bash -lc '
  set -eo pipefail
  cd /src
  export LC_ALL=C
  export JAVA_HOME=/src/prebuilts/jdk/jdk8/linux-x86
  export DUET_BUILD_GOROOT=/opt/go1.10.8
  if [[ -f /opt/duet-native-clang-enabled.json ]]; then
    export DUET_NATIVE_CLANG_BIN=/opt/duet-native-clang-prebuilts/linux-x86/clang-4053586/bin
  fi
  export JACK_SERVER_VM_ARGUMENTS="-Dfile.encoding=UTF-8 -XX:+TieredCompilation -Xmx3g"
  export PATH="$JAVA_HOME/bin:$PATH"
  bash /port/tools/start-native-jack.sh
  # Before lunch: it reads the product makefiles, and duet.mk needs the keys for a user build.
  if [[ -n "$3" ]]; then export DUET_RELEASE_KEY_DIR="$3"; fi
  source build/envsetup.sh
  lunch "duet-$2"
  # Native host javac avoids the very slow emulated JVM bootstrap. Keep java
  # itself on the original x86 JDK for AOSP tools with x86 JNI dependencies.
  export PATH="/opt/duet-java-tools:$PATH"
  # Every image gets its own build date and number, hence fingerprint. Two parts,
  # both needed (Test V42, three builds):
  # 1. They are given to kati here, before the first make. Kati computes them when
  #    it reads the makefiles, and main.mk and the core Makefile write them to
  #    out/build_date.txt, build_number.txt and build_fingerprint.txt with a $(shell)
  #    that kati runs again on every make to see whether to read the makefiles again,
  #    so files written by hand were put back. Kati notes the variables it reads: a
  #    new value makes it read the makefiles again (some minutes). Format of the
  #    AOSP default (version_defaults.mk).
  # 2. The files holding them are made again. Their rules read those values only
  #    when they run, so that a new build number alone rebuilds nothing (main.mk),
  #    and they run only when their other inputs change.
  # PackageManager handles a boot with a new fingerprint as a system update
  # (permissions and code caches of system apps), and logs tell builds apart by it.
  export BUILD_DATETIME="$4"
  export BUILD_NUMBER="eng.${USER:0:6}.$(date -d @$BUILD_DATETIME +%Y%m%d.%H%M%S)"
  # Only build.prop reads this one, so it is not part of either point above; it
  # is exported here with the others so that kati sees all three at once.
  if [[ -n "$5" ]]; then export BUILD_DISPLAY_ID="$5"; fi
  rm -f out/target/product/duet/obj/ETC/system_build_prop_intermediates/build.prop
  rm -f out/target/product/duet/root/default.prop
  # Package exclusions must not leave obsolete APKs in the staged system tree.
  # The supported target clears install outputs while retaining compiled objects.
  if [[ "${1:-0}" == 1 ]]; then make -j6 installclean; fi
  # Verify the boot entry, USB daemon/helper and full SELinux policy first.
  make -j6 init adbd duet-testfile-init duet-init-check duet-usb-check sepolicy
  make -j6 systemimage
  # Android 8.1 mkbootfs reads the staged system fs_config_files, but the ramdisk
  # upstream dependency list does not include it. Regenerate this reproducible
  # output after staging system so root-entry permissions cannot stay stale.
  rm -f out/target/product/duet/ramdisk.img
  make -j6 ramdisk
  # Which module made each file of the image. A release has to hand out the source
  # of every copyleft file in it (collect-copyleft-sources.py), and the only thing
  # that says which module a file came from is this one; it has to come from the
  # build that made the image, and nothing else here asks for it. It describes the
  # build rather than taking part in it, so it changes neither image: it is made
  # after both, and the receipt below still names the images by their contents.
  #
  # Deleted first because its rule has no prerequisites (build/make/core/tasks/
  # module-info.mk): make calls the file up to date for as long as it exists, so
  # one left by an earlier build is never rewritten. The copy this found was a
  # week old, which is how collect-copyleft-sources.py came to refuse it.
  rm -f out/target/product/duet/module-info.json
  make -j6 out/target/product/duet/module-info.json
' duet-aosp-build "$duet_installclean" "$duet_variant" "$duet_keys" "$duet_datetime" "$duet_version"

# Written only after a build that cleared the staged tree, and only once that
# build succeeded: the stamp says "this tree was staged from these makefiles,
# with nothing left over from before them".
if [[ "$duet_installclean" == 1 ]]; then
  printf '%s' "$duet_config_now" > "$duet_config_stamp"
fi
