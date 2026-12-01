# ARM Android runtime check

This test runs the built AOSP ARM `dalvikvm`, ART and Java core libraries in a VExpress QEMU without network. The system image is attached read-only as an SD card file, `/data` is a size-limited RAM file system, and the test runs as the shell user with SELinux enforcing. It starts no Android framework or launcher and touches no device hardware.

`ArtSmoke.java` checks that every precompiled boot image is mapped, UTF-8, a SHA-256 known answer, big integers, the native compression library, a shared file mapping and its flush, and four-thread allocation with garbage collection. It creates one file in its own RAM directory and deletes it. Success needs Java to report all 12 checks passed, exit 0, SELinux enforcing 1, a clean QEMU shutdown and an unchanged system image hash. Android's log must actually be captured, and there must be no child crash or fallback to running without a boot image.

It needs a full AOSP build, the converted and checked raw system image, and a real build of `tools/build-aosp-runtime-test-kernel.sh`. The runner uses the real ramdisk, init and policy, adding only a synthetic test rc, the test DEX, a run script and a dedicated label for the VExpress virtual block device. All input hashes, VM arguments, the raw serial log and the result go into a new directory given on the command line; old results are never overwritten.

The test kernel is derived from the configuration that passed the public interface tests, with a virtual SD reader added. Amazon's generic MMC source has two unguarded Lab126-only references, so the two conditional fixes in `patches/test-kernel/` are applied in the separate test tree only. The device kernel keeps its own build records; the virtual reader's results are not evidence about the real eMMC or DMA.

```sh
python3 /mnt/port/tools/aosp-runtime-smoke/run.py \
  --system-image /mnt/build-share/aosp-images/system.raw.img \
  --output /mnt/build-share/aosp-runtime-smoke-v1
```

A missing input, a compile error, a timeout, a Java failure, an unclean shutdown or a changed image is never counted as a pass. Success covers only the runtime checks above, not the whole Android system.

`--check-strings` also runs the Cortex-A9 Bionic string-copy regression: 29,376 cases of `strcpy`, `stpcpy` and `strcat` covering lengths, alignment, return pointers, bytes outside the bounds and guard pages, through the real dynamic libc with compiler built-ins off. It reproduced an illegal instruction in the original image's `strcpy` and passes after two assembly store fixes.

## Runs on userdebug images only

The test has init copy the payload into `/data` and start a service in the shell domain to run it. **A release (`user`) image does not allow that**, and no other directory helps, because three of AOSP's own `neverallow` rules close every route:

- `/data/local/tmp` (`shell_data_file`): shell may read and execute there, but `init.te`'s `neverallow init shell_data_file:dir { write add_name remove_name }` keeps init from writing to it (`init: Unable to open '/data/local/tmp/art-smoke.jar': Permission denied`).
- `/data/nativetest` (`nativetest_data_file`): init may write, but `shell.te` only lets shell read and execute there under `userdebug_or_eng`, and `domain.te`'s `neverallow { domain userdebug_or_eng(-shell) } nativetest_data_file:file no_x_file_perms` forbids execution for **every domain** on `user`.
- Leaving the service in the init domain (which can read `/data/nativetest`): `init.te`'s `neverallow init { file_type fs_type }:file execute_no_trans` forbids init from exec without a domain transition.
- `androidboot.selinux=permissive` is ignored by init on a `user` build (`ALLOW_PERMISSIVE_SELINUX` is only on for userdebug/eng).

Running it on a release image would mean adding policy rules to the image, trading the system for a test; that is not done. `tools/run-tests.py` lists these three as "not run here" when the export is `user`, with the reason; build a userdebug image from the same tree to run them. That is not direct evidence about the release image: the two variants differ in the debug tools, `ro.debuggable` and the `userdebug_or_eng` policy, while the ART boot files are byte for byte the same, so "this tree's runtime and services start" carries over and "the release policy allows it" is checked on the device.
