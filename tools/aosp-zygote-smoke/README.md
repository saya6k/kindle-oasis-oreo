# Zygote preload and listening check

Uses the real system image, ramdisk, SELinux policy and Zygote in a 512 MB single-core Cortex-A9 QEMU without network. The real `init.zygote32.rc` is kept except for `--start-system-server`, so that the preload phase is checked on its own; Zygote is not replaced, and the fonts, graphics libraries and system-call filter are initialised as usual.

The test uses a size-limited RAM data directory and a read-only system. Its reduced rc keeps the product rc's `setrlimit 13 40 40`, so that a missing start condition does not demand extra permissions. The service files must match the exported image's file list.

Success is the real Zygote log reporting `Accepting command socket connections`, the process staying up two more seconds, SELinux still enforcing, no crash, a clean shutdown and an unchanged image hash. It does not cover forking APKs, SystemServer, the launcher, device hardware or reading performance.

```sh
python3 /mnt/port/tools/aosp-zygote-smoke/run.py \
  --system-image /mnt/build-share/aosp-images/system.raw.img \
  --output /mnt/build-share/aosp-zygote-smoke-new
```

## Runs on userdebug images only

The test has init copy the payload into `/data` and start a service in the shell domain to run it. **A release (`user`) image does not allow that**, and no other directory helps, because three of AOSP's own `neverallow` rules close every route:

- `/data/local/tmp` (`shell_data_file`): shell may read and execute there, but `init.te`'s `neverallow init shell_data_file:dir { write add_name remove_name }` keeps init from writing to it (`init: Unable to open '/data/local/tmp/art-smoke.jar': Permission denied`).
- `/data/nativetest` (`nativetest_data_file`): init may write, but `shell.te` only lets shell read and execute there under `userdebug_or_eng`, and `domain.te`'s `neverallow { domain userdebug_or_eng(-shell) } nativetest_data_file:file no_x_file_perms` forbids execution for **every domain** on `user`.
- Leaving the service in the init domain (which can read `/data/nativetest`): `init.te`'s `neverallow init { file_type fs_type }:file execute_no_trans` forbids init from exec without a domain transition.
- `androidboot.selinux=permissive` is ignored by init on a `user` build (`ALLOW_PERMISSIVE_SELINUX` is only on for userdebug/eng).

Running it on a release image would mean adding policy rules to the image, trading the system for a test; that is not done. `tools/run-tests.py` lists these three as "not run here" when the export is `user`, with the reason; build a userdebug image from the same tree to run them. That is not direct evidence about the release image: the two variants differ in the debug tools, `ro.debuggable` and the `userdebug_or_eng` policy, while the ART boot files are byte for byte the same, so "this tree's runtime and services start" carries over and "the release policy allows it" is checked on the device.
