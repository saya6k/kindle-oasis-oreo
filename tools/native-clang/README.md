# Optional ARM64 host Clang

readom's Linux build VM is ARM64 while AOSP 8.1 ships x86 host tools. This optional speed-up builds an ARM64 host compiler from the LLVM/Clang commits that the original toolchain's `repo.prop` names, cutting the x86 emulation cost of every compile command. Android code is still generated as ARM32 with the original arguments, and the i386/x86_64 targets used to build other tools stay. **On an x86-64 build host (the container in [docs/build-environment.en.md](../../docs/build-environment.en.md)) it is not needed and not used.**

## Versions and what is replaced

- LLVM: `40629e6d4dbbaa22cf42174790b45a8075ed3971`.
- Clang: `d3aef9bb1abef05fe425b86e8023214d39fe6acd`.
- The original directory: `prebuilts/clang/host/linux-x86/clang-4053586`, version `5.0.300080`.
- Only the host `clang`/`clang++` executables are switched; the Python wrapper, resource directory, target runtimes, sanitizers, libFuzzer and other tools stay. No AOSP test is removed or disabled.
- Soong and Make use this project's `DUET_NATIVE_CLANG_BIN` patch; `LLVM_PREBUILTS_BASE`, which would change the target runtime selection, is not set.

`../build-native-clang.sh` checks the source commits and a clean tree in an isolated VM and builds the candidate compiler. LLVM's own tests and examples are not built, so this does not mean the compiler passed the full upstream suite.

## Making and enabling it

The paths are the build VM's. Prepare the AOSP build environment and the original toolchain with the project's scripts first, and never change a running AOSP build.

1. Run `../build-native-clang.sh`; it produces `/home/builder/duet-native-clang/build/bin/clang-5.0` and `/mnt/build-share/native-clang/native-build-result.json`.
2. Freeze a copy with `prepare-prefix.py --binary <candidate ELF> --original-prefix <original Clang directory in the VM> --store /home/builder/toolchains/duet-native-clang --receipt <record>`. The directory key is a hash of the compiler, the wrapper and the adapter scripts; an existing copy is never overwritten.
3. Bind the copy's `host/` read-only to `/opt/duet-native-clang-prebuilts` in the chroot. Keep the original toolchain. Do not create the enable marker yet.
4. Collect four real commands from the build graph with `ninja -t commands <target>` into JSON `{object path: command}`. The current samples are `PreInit.c`, gralloc `mapper.cpp` and ART `mem_map.cc` for i386 and x86_64. Only single compile commands of the fixed toolchain are accepted.
5. In the chroot, run `compare.py --commands <JSON> --output <new temporary directory> --native-prefix /opt/duet-native-clang-prebuilts/linux-x86/clang-4053586`. It runs the original and candidate compilers again into separate directories and keeps driver traces, arguments, dependency-file content hashes and object hashes. With only debug sections and `.comment` removed, the whole ELF object is compared, including code, data and relocations.
6. When all four objects and dependency files match and the compilers did not change during the test, save `result.json` as `/mnt/build-share/native-clang/verified-comparison.json`. `record-activation.py` writes `/mnt/build-share/native-clang/activation.json`, checking the result and the frozen files again.
7. The regular build runs `../provision-native-clang.sh` under the AOSP lock, verifies the compiler, the copy, the comparison scripts and the result hashes, checks the bind source and its read-only state, and then writes the enable marker in the chroot.

Deleting `activation.json` makes the next build remove the marker and use the original toolchain. A configuration that exists but is invalid stops the build. Do not delete it or switch mounts during a build.

## What the evidence covers

The four real commands matched in objects and dependency content and were used in full AOSP builds. Faster sample compiles prove only those samples' host time; they do not promise a whole-system time or prove that every possible compile input behaves the same. The complete image and a device start are verified separately.
