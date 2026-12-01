# Android key service check

Starts the built Binder/HwBinder service managers, software Keymaster, Keystore, Gatekeeper and the log service in an isolated single-core 512 MB Cortex-A9 QEMU. The system image is read-only, data lives only in a size-limited RAM file system, and SELinux stays enforcing.

The Java client runs as shell. It initialises an application context through the real `ActivityThread.systemMain()` and registers the AndroidKeyStore provider; no substitute key service or faked crypto is used. Seven checks cover: the test alias absent in a new directory, generating a key, the API not exporting the raw key, getting it back by alias, AES-GCM encryption and decryption, refusing tampered ciphertext, and deleting the key. Aliases and inputs are fixed; no account or network is touched.

It verifies only that software key service chain. It does not prove hardware key isolation, protected persistent storage, lock-screen authentication, a whole APK life cycle or any app's sign-in. Gatekeeper is started as the real service but its authentication API is not called.

```sh
python3 /mnt/port/tools/aosp-service-smoke/run.py \
  --system-image /mnt/build-share/aosp-images/system.raw.img \
  --output /mnt/build-share/aosp-service-smoke-new
```

Use a new output directory every time. The runner checks the hashes of the exported image and its ramdisk and keeps the inputs and the console log. Success needs all seven checks, a clean shutdown, no crash, SELinux still enforcing and an unchanged system image; an exit without the pass marker is not success.

## Runs on userdebug images only

The test has init copy the payload into `/data` and start a service in the shell domain to run it. **A release (`user`) image does not allow that**, and no other directory helps, because three of AOSP's own `neverallow` rules close every route:

- `/data/local/tmp` (`shell_data_file`): shell may read and execute there, but `init.te`'s `neverallow init shell_data_file:dir { write add_name remove_name }` keeps init from writing to it (`init: Unable to open '/data/local/tmp/art-smoke.jar': Permission denied`).
- `/data/nativetest` (`nativetest_data_file`): init may write, but `shell.te` only lets shell read and execute there under `userdebug_or_eng`, and `domain.te`'s `neverallow { domain userdebug_or_eng(-shell) } nativetest_data_file:file no_x_file_perms` forbids execution for **every domain** on `user`.
- Leaving the service in the init domain (which can read `/data/nativetest`): `init.te`'s `neverallow init { file_type fs_type }:file execute_no_trans` forbids init from exec without a domain transition.
- `androidboot.selinux=permissive` is ignored by init on a `user` build (`ALLOW_PERMISSIVE_SELINUX` is only on for userdebug/eng).

Running it on a release image would mean adding policy rules to the image, trading the system for a test; that is not done. `tools/run-tests.py` lists these three as "not run here" when the export is `user`, with the reason; build a userdebug image from the same tree to run them. That is not direct evidence about the release image: the two variants differ in the debug tools, `ro.debuggable` and the `userdebug_or_eng` policy, while the ART boot files are byte for byte the same, so "this tree's runtime and services start" carries over and "the release policy allows it" is checked on the device.
