# AOSP 8.1 ART host tools under QEMU linux-user

readom's ARM64 build VM runs AOSP's x86 host tools through QEMU 6.2. The Android ARM target runtime stays as it is; the two patches below change only the non-Android Linux x86 host ART memory handling. **On an x86-64 build host these tools run natively and the problems below do not occur.**

A full build exposed two problems in turn:

| Failure | Smallest reproduction | Fix |
| --- | --- | --- |
| `dex2oatd` building the ARM boot image failed its low-4 GiB pointer check | `map32-probe.c`: `MAP_32BIT` returns a high address while a plain low hint works | `0001-host-x86-low4g-allocation.patch` selects ART's existing bounded low-address allocator |
| After that, garbage collection hit `Bad Baker pointer` | `madvise-probe.c`: the emulated x86 process gets success but its 65536 bytes stay non-zero; a native ARM64 process is zeroed correctly | `0002-host-x86-explicit-madvise-zeroing.patch` selects ART's existing explicit zeroing path |

Both keep the debug assertions, Baker/read barriers, garbage collection and the default build parallelism. The second also reproduced in a single-threaded dex2oat replay, so lowering parallelism was not taken as a fix.

Upstream QEMU 6.2's [`TARGET_NR_madvise`](https://github.com/qemu/qemu/blob/v6.2.0/linux-user/syscall.c#L11141-L11147) returns success without the `MADV_DONTNEED` anonymous-page discard semantics, matching the reproduction. Do not generalise this to every QEMU version or to system emulation.

## Reproduction and regression

The two small programs only allocate, check and free their own anonymous memory; they read no device and change no settings. `map32-probe.c` is a Linux x86 probe and must be built with an x86 compiler; `madvise-probe.c` can be built for both the native and the emulated architecture. 0 means the host contract holds, 1 that the difference reproduced, anything else that the probe itself did not finish.

The product regression is `tools/build-aosp-host-art.sh`: it takes the same lock as a full build, applies the patches in order and rebuilds `dex2oatd` and the real ARM `boot.art` target. A passing probe or a compiled host tool does not replace that target succeeding, and partly generated `.art`/`.oat` files are not valid build output. It proves only the host build path, not that Android starts on a device.

## Host Java packaging

With QEMU, the original x86 JDK's `jar` and JarJar kept a CPU busy for minutes. The same inputs through the same JDK with interpretation only finished in about 3.1 s and 21.8 s, and a native Java 8 comparison gave the same class and resource content for 1752 JAR entries and 1087 JarJar entries (plain JARs differ only in JDK-version manifest metadata).

The `java`/`jar` wrappers on the build path still run AOSP's original JDK, adding `-Xint`/`-J-Xint`, and keep the original JAR implementation, manifest metadata and x86 JNI libraries. Jack and javac use native Java 8. The interpretation option affects only the host JVM, not Android's ART compilation, JIT, GC or security checks.

`javadoc` runs AOSP's original `tools.jar` and Doclava on native Java 8 with `LC_ALL=C` and all `-J` JVM arguments kept; native and x86 runs gave byte-identical output for the API lists and every stub. Only the host execution changes; Android's runtime and compile options are untouched.
