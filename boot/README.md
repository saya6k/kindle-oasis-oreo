# Boot chain

All the code between "tap in the Kindle library" and "Android's init is running".
This whole block is **GPL-2.0-only** (see [THIRD_PARTY.en.md](../THIRD_PARTY.en.md)): the handover module is a
kernel module, and the other programs are distributed with it.

```
handoff/          the handover module duet_first_kernel.ko: inside the stock kernel it loads
                  Readom's kernel and boot arguments into memory and jumps to them. It writes no
                  partition and changes no boot loader. tests/ holds the QEMU fixtures
handoff-init/     PID 1 after the handover: puts back the PMIC registers the stock suspend path
                  left at their suspend levels (LDO7 "keeper" 1.8 V -> 3.2 V, BUCK1 sequencing),
                  loads the EPDC driver, redraws "starting Android", then execs the storage entry
launcher/         what the tap in the library runs (takes the lock, rotates logs, writes the
                  report area, calls the installer)
devicedata/       reads the device's own data from the stock system on every start (waveform,
                  Wi-Fi calibration, storage layout)
profiles/         the model description, one JSON per machine
build_module.py   builds the handover module
build_launcher.py builds the launcher and helper
build_entry.py    packs all of the above + kernel + installer + screens into one Readom.sh
```

## Two decisions that shaped it

**The entry carries no device data.** The waveform, Wi-Fi calibration and MAC differ on every
machine, so they are read on each start (`devicedata/`) and never packed into a release. That is
what makes the project publishable; otherwise a release would carry one Kindle's identity. The
entry's build receipt says `contains_device_data: false`.

**The boot image stays the same.** When `boot-*.art`/`.oat`/`.vdex` change, the compiled code
of every app in `/data` is invalidated and the first start after an upgrade recompiles them
(minutes per large app). So framework resources only change values, never add names. The reasons
are in [readom:docs/design/release-build.md](https://github.com/hbyxabc/readom/blob/1ff87b9/docs/design/release-build.md).

## How this code is tested

The handover cannot be tested on the host, so there are QEMU fixtures: a first-stage Linux loads
the module, is refused what it should refuse, and jumps to the second stage. They are
`handoff-in-qemu` and `handoff-client` in the suite and need the loader kernel from the build
machine. The logic of `launcher/` and `devicedata/` has host tests (`user-log`, `device-data`,
`launcher-name`, `launcher-call-sites`, `handoff-start-picture` and others);
`tools/run-tests.py --list` lists them all.
