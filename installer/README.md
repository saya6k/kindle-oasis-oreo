# On-device installer

The user copies one file, `Readom.sh`, into the Kindle's `documents`. Tapping "Readom" in the Kindle library then installs, upgrades, repairs and starts Android on the device. On the Oasis 1 builds the system payload is copied next to it (`readom-system-<version>.img.zst`); the entry also has an **ordered list of download origins** (up to four), tried in order, which this repository's builds leave pointing at a `.invalid` host.

This page is for people changing the installer and the entry: what the design is, why, and on what evidence. The user's installation steps are in `README.en.md` ("Installing").

## Parts

| Part | Where | What it does |
|---|---|---|
| Entry | `boot/build_entry.py`, `boot/build_launcher.py`, `boot/launcher/` | packs the handover module, kernel, public initramfs, installer and screens into one `Readom.sh`; one tap installs, then starts Android |
| Release payload | `installer/build_payload.py` | the zstd packages of the system image and the empty data image, and a manifest with their sizes and SHA-256 |
| Unpacker | `installer/unpack/` | checks a payload and expands it into the image file |
| State machine | `installer/install/` | makes sure the user area holds this version's system image and a usable data image, and supplies what is missing |
| Install screens | `installer/screens/render_screens.py`, `installer/install/screen.c` | the messages: laid out as bitmaps at build time, assembled into a PNG on the device and handed to the stock `eips -g` |
| Logs and diagnostics | `boot/launcher/userlog.c` | one log folder per tap, the last 5 kept; kernel logs filtered by an allow list |
| Recompiling apps after an upgrade | `patches/aosp-frameworks-base/` `0026`, `0047`, `0051` | after the boot image changes, Android recompiles the apps in `/data` on the first start |
| On-device check | `installer/probe/` | measures which stock-system capabilities the installer can rely on |

- **The entry carries no device data**: the panel waveform, Wi-Fi calibration, ATAGs, storage layout and the data image UUID are generated from the stock system on every start (`boot/devicedata/`).
- **There is one kind of entry, the one that installs a release.** It carries no test scaffolding: no test init rc, no resident logcat capture, no diagnostic switches, no gate holding the framework, no keep-awake switch. After the stock command line, the kernel command line adds only `loglevel=1`, `panic=5`, `rdinit=` and the keys `androidboot.hardware` and `androidboot.init_rc` (`CMDLINE_ANDROID` in `build_entry.py`).
- **The storage entry** compares the system image's record (size, modification time, each extent on the FAT) on every start; when it matches the image is not read through again; only a changed image is read once and checked against its SHA-256 (`device/amazon/duet/preinit/SystemStamp.h`).

## Release payload

`installer/build_payload.py` runs on the build machine (`tools/build-duet.sh` calls it with `--data-bytes 1879048192`).

| File | Size | Expanded | Goes |
|---|---|---|---|
| `readom-system-<version>.img.zst` | about 190 MB | 536.9 MB (512 MiB) | not in the entry; copied to `documents` (or downloaded from the origin list) |
| `readom-data-<version>.img.zst` | 61 KB | 1.88 GB (1.75 GiB) | inside `Readom.sh`, not shipped on its own |

- Both images are zstd (level 19, an 8 MiB window, the most `duet-unpack` accepts), so the device needs one decoder and 8 MiB of decoding memory. The empty data template is small enough to live inside `Readom.sh`.
- **`build_payload.py` makes the data template itself, from an empty directory.** AOSP's `userdata.img` is not empty: `make userdataimage` packs whatever `$OUT/data` holds, which is where test modules are installed. The template is made with `make_ext4fs` from an empty directory and holds only `lost+found`; the script checks the superblock (11 inodes, the whole image size) and refuses anything else.
- The manifest (`manifest.json`, schema 4) records each file's size and SHA-256 before and after compression, the build time (`built`), the data format (`data_format`, 1: Android 8.1 with 1.75 GiB, see `device/amazon/duet/BoardConfig.mk`) and the boot image hash (`boot_image_sha256`, which decides whether an upgrade warns about recompiling).
- To check: expand both files with `duet-unpack` on the build machine (the ARM build under QEMU); the expanded SHA-256 must match the manifest (`installer/unpack/test_unpack.py --payload`).

## Installation

### Release files

| File | Content | Size |
|---|---|---|
| `Readom.sh` | entry script + static helper (install and start) + empty data image template + manifest + certificates + screens | about 7.9 MB |
| `readom-system-<version>.img.zst` | the system image (zstd) | about 190 MB; exact bytes change with every build and are in the payload manifest |

- **Manifest**: the version, the system payload's file name, size and SHA-256, the expanded size and SHA-256, the download origins.
- **Certificates**: Mozilla's whole root store as extracted by curl (`installer_ca_bundle` in `source-lock.json`, MPL-2.0), passed to the stock `curl --cacert`.
- **The manifest is inside `Readom.sh`** and not downloaded: trust comes from the one file the user copies, and the payload is checked by its SHA-256 without a separate signature.

### User area layout

```
/mnt/us/android/
├── system.img          512 MiB
├── data.img            1.75 GiB
├── state               install state (below; written to a temporary file, fsynced, renamed)
├── report.bin          report area, 64 KiB (written by Android, read by the installer and launcher)
├── kindle-assets/      sleep pictures, fonts and settings icons copied from the Kindle (launcher)
├── download/           .part files being downloaded and finished payloads
└── logs/<time>-<pid>/  the logs of each tap, the last 5 kept
```

### The `state` file

```
schema=1
system=ready <version> <expanded SHA-256>   or system=writing (half written, unusable)
boot=<64 hex digits>                     the system's ART boot image, written together with the line above
data=ready 1                             or data=writing (being made from the template)
compiling=1                              the apps in the data image may still be recompiling for a new boot image
compiling_after=<number seeded when set> the start this notice waits for must come after it (below)
android=<the one handled>                the report area's Android start counter (only for de-duplicating refusals)
```

- A missing line means that image does not exist yet.
- `android=` is written by a tap that could read the report area, `android=0` included, and not by a tap that could not. Without it, the report in the area is not taken as seen: the next tap only records its number and concludes nothing from it.
- One rule: **an existing data image is never overwritten.** Only when `state` says `data=writing` (the installer's own half-made image) is it made again.
  - No state about the data image but a `data.img` on disk (made before the state file, or the state file lost): **its format cannot be known**, so it is judged by this version's format and its size: the right size is kept (and the format written back), the wrong size is E304 and left alone. Size is the only evidence, so **two formats must never share a size**.
  - `state` says there is a data image but the file is gone: the user deleted it (which resets Android's data); a new empty one is made.
  - With `data=ready`, the state file and its directory must be on disk before Android starts (`hand_over()` in `install.c`); if that cannot be confirmed, E402 and no Android. Otherwise a record still only in the page cache could read `data=writing` after a power loss, and the next tap would overwrite the used data image with the empty template.

### What each tap does

Every step can be re-entered. After a power loss, a forced restart, or the library killing the script when the user leaves, the next tap carries on.

1. **Check the machine**: the stock `eips` hash, the stock kernel version string, whether device data can be extracted. A wrong model or firmware is E101 and nothing is changed (if `eips` itself does not match, nothing can be drawn and it just exits).
2. **Lock**: `flock` on `android/` until Android starts. sh_integration only `kill -9`s the process it started when the user leaves ([source](https://github.com/KindleModding/sh_integration/blob/main/launcher/main.c)), so the installer goes on as an orphan; a second tap cannot take the lock and only says "installing" (E103).
3. **USB**: a Kindle connected to a computer is E104, checked on every tap before installing and starting.
4. **Read the report area and `state`**: first the report the last Android start left (below). If the system image's version and SHA-256 match this entry with the right size, and the data image's format and size match, it starts at once: no battery check, no image touched. The storage entry checks the system image again at boot.
5. **Otherwise install**:
   1. A data image of another format: E304, nothing changed, before the system image is written.
   2. Battery at least 40 % or charging, otherwise E102; an unreadable level does not block.
   3. Space: how much is missing is computed once; too little is E401 with the number of MB. The order is download, write the system image, delete the payload, make the data image, so the space needed at once is the larger of "payload + system image" and "system image + data image". A first installation needs 512 MiB + 1.75 GiB plus 64 MiB left for the stock system.
   4. Cross-link check (`fatcheck.c`): **the images this tap will overwrite that are longer than 0** are checked against the FAT at their current length, every cluster belonging to that file only. Only a confirmed shared cluster is **E404** (`installer/install/fatcheck.h`); when the question cannot be answered, it logs one line and installs. **E404 means not one byte was written into an image.**
   5. System payload: first a file of the same name and size in `documents/` or `android/download/`. Otherwise a download: Wi-Fi connected (else E202), the clock not earlier than the build time minus 24 hours (else E203; a certificate failure, curl 60, is E203 too). The stock `curl` uses HTTPS only, with the bundled certificates, resuming with `-C -` into `download/<name>.part`. The origins are tried in order; an origin answering 404/410/416 or a wrong length does not have the file and the next is tried; all saying so is E303. A transfer under 1 KB/s for 60 s ends and resumes; 2 x origins attempts in a row without progress, or 6 x origins in all, is E201.
   6. Expand the system image (`duet-unpack`): the payload's SHA-256 is checked first, and only then, before the first byte, does `state` say `system=writing`, so a damaged payload leaves the old system usable. Afterwards `system=ready`, and once the state is on disk the payload is deleted.

        | Result | Meaning | Action |
        |---|---|---|
        | 1, 2 | payload incomplete or damaged | delete it, E302 |
        | 3 | release defect | E303 |
        | 4 | not enough space | E401 |
        | 5 | read/write error | E402 |
        | 6 | out of memory | E403 |
        | 7 | the state could not be recorded before the first byte | E402 |

   7. Data image: when missing, `data=writing`, expand the built-in template, then `data=ready 1`.
6. **Start**: the 90-second start limit, paused during installation, starts again here.

During installation the stock screen saver is held off (`lipc-set-prop com.lab126.powerd preventScreenSaver 1`) and restored afterwards.

**Turning Wi-Fi on for a download does not let the stock firmware update**: the jailbreak disables and renames the OTA daemon.

### Error codes

A tap that stops on an error screen does not exit at once: the sh_integration launcher redraws the library about 1.2 s after the script exits, so the entry grabs the touch screen (`EVIOCGRAB`, taken and released only with no finger down) and waits for one tap after the final screen. The touch screen is grabbed from the first screen of the run (`kindle_take_touch`, on the Oasis 1 too), so the stock pull-down menu cannot cover the progress screen; a progress screen not redrawn for 30 s is redrawn whole (`REPAINT_MS`). Waiting for the tap ends after 10 minutes, when the Kindle has slept, on a stop request, or when the script running it is gone (`kindle_hold_screen` in `kindle.c`). Every error screen ends with "tap the screen to go back to the library".

| Code | Situation | What the user does |
|---|---|---|
| E101 | not a Kindle Oasis 1, or firmware not 5.16.2.1.1 | nothing was changed; update older firmware to 5.16.2.1.1; if "Readom" is gone from the library, jailbreak again |
| E102 | battery below 40 % and not charging | charge and tap again |
| E103 | the installation of an earlier tap is still running | wait for it |
| E104 | the Kindle is connected to a computer (the stock kernel does not suspend during a USB session, so it cannot hand over; checked before anything is changed; a charger is fine) | unplug the cable and tap again |
| E201 | the download failed | check Wi-Fi and tap again, or copy the payload in by hand |
| E202 | a download is needed but Wi-Fi is not connected | connect Wi-Fi, or copy the payload into `documents` |
| E203 | the download cannot be checked as safe: the clock is before the release, or the certificate check failed | check the Kindle's date and time first |
| E302 | the payload is incomplete or damaged | it was deleted; tap again or copy it again |
| E303 | the payload does not match the manifest, or the release lacks the file (a release defect) | report the problem |
| E304 | the existing data image's format or size is not this version's | use the previous `Readom.sh`, or delete `android/data.img` |
| E401 | not enough space (shows how many MB are missing) | delete books and tap again |
| E402 | read/write error | restart the Kindle and try again |
| E403 | out of memory | restart the Kindle and try again |
| E404 | the Kindle drive's file system is inconsistent (the place to write is shared with another file) | nothing was written there; check and repair the drive on a computer and tap again |

### Not yet verified on a device

- Whether an orphaned installer goes on after the library kills the script, and whether the next tap says E103.
- Switching origins on a slow origin, and 404 as E303 (Oasis 1 builds install from `documents`).

## Unpacker `unpack/`

`duet_unpack()` checks the payload's size and SHA-256 first and writes nothing if they are wrong, then expands the zstd into the image file while hashing the output. The installer links it directly; the `duet-unpack` command line is for tests and by hand. Only zstd 1.5.6's decompressor is linked (`installer_zstd` in `source-lock.json`, BSD-3-Clause or GPL-2.0-only).

- **Writing**:
  - It overwrites the existing image in place and truncates to the manifest size, so an upgrade does not need room for two. The image is unusable until finished; a rerun starts over.
  - Every 8 MiB is pushed to the device and dropped from the page cache: the stock system has about 10 MB free, and the progress shown is what reached the disk.
  - The zstd window is limited to 8 MiB; frames that need more are refused without allocating.
  - The `before_write` callback runs after the checks and the space check, before the first byte; the installer marks `state` as half written there.
- **Results** (`unpack.h`): 1 incomplete, 2 damaged, 3 payload defect, 4 no space (with how many bytes are missing), 5 read/write error, 6 out of memory, 7 stopped by `before_write`.
- **A frame ending exactly when the output buffer fills**: when the expanded size is a multiple of the 1 MiB output buffer and a frame ends just as it fills, the loop must not call the decoder again (it would report "stream ended mid-frame"). Both real images are multiples of 1 MiB, so a test triggers this edge on purpose.
- **Tests**: `unpack/test_unpack.py`, the ARM build under QEMU: multiple frames, skippable frames, a frame ending at the buffer edge, too large a window, truncation, damage, a wrong manifest size, too little space; given a real payload, both files are expanded and timed.

## State machine `install/`

| File | Content |
|---|---|
| `install.c`, `install.h` | the state machine, `inst_ensure()`; everything external (battery, network, clock, download, screen, logs) goes through the `inst_ops` interface, so tests can replace it |
| `kindle.c`, `kindle.h` | the stock-system implementation: battery (`lipc-get-prop`, the cover battery included) and Wi-Fi, screen saver, `/usr/bin/curl`, `eips`; any stock tool not returning within 15 s counts as failed; the directory lock |
| `test_driver.c`, `test_install.py` | built natively on the build machine with AddressSanitizer and UBSan; small images and a fake environment check the user area's result item by item |

The tests cover installing from `documents/`, tapping again (no battery check, nothing written), upgrading with the data kept, a damaged payload during an upgrade, a wrong data format, the preconditions (E102, E202, E203, E401), downloads (resuming, stalls, 404, a larger file, half-copied files, damage), power loss at every write, data images the installer never recorded, and the report area.

### Joining the entry

- `boot/build_entry.py` takes `--installer` (`build_payload.py`'s output), `--screens` (`render_screens.py`'s), `--release-url`, `--ca-bundle` and `--zstd-archive` together and hands them with the exported `system.raw.img` to `boot/build_launcher.py`; the helper is then built with `DUET_INSTALLER` and runs the installer after the stock checks and before loading the handover module.
- Build-time checks: the system image path must be `android/system.img` with the payload manifest's size and SHA-256; the data image `android/data.img` with the template's expanded size; the certificate store and zstd source must match `source-lock.json`; the screens must be rendered from the same payload and model profile.
- **Download origin**: `--release-url` names the directory of the assets; `tools/build-duet.sh` passes a `.invalid` host, so these builds install only from `documents`.
- **Exit codes**: the helper exits 3 only when the reason is already on the screen; for any other non-zero exit the entry script prints one English fallback line with `eips` (`ANDROID DID NOT START. FREE SOME SPACE ON THE KINDLE DRIVE AND TAP AGAIN.`) and holds it until a tap.

## Warning about recompiling only when the boot image changed

Apps are recompiled by ART according to the boot image (an odex records which boot image it was compiled against; patch `0026` asks `getDexOptNeeded` and skips what is unchanged), not the build fingerprint or the version. Most upgrades keep the 45 `boot-*.art/oat/vdex` files byte for byte, so most upgrades recompile nothing, and `BOOT_UPGRADE` is shown only when the boot image really changed.

| Stage | What it does |
|---|---|
| `export-aosp-images.py` | records `boot_image` in the receipt: the `boot*` files under `/system/framework/arm` of **the exported image**, sorted, names and content hashed together |
| `build_payload.py` | `boot_image_sha256` in the manifest (schema 4) |
| `build_launcher.py` | `duet_release.boot_image`, and `ro.build.version.incremental` read from the exported image's `build.prop` as `duet_release.build_incremental` (the completion report's identity) |
| `install.c` | a `boot=<hex>` line written **together with** `system=ready`; `upgraded = new system && data kept && boot image changed`, decided before anything is written |

- **No record counts as changed.** One extra warning costs a glance; a missing one leaves the user waiting without knowing why.
- **No record is filled in for a state file that lacks it**, because that would trust the very record in question.
- **The same boot image does not mean an earlier recompile finished**: `compiling=1` stays.

On the Oasis 1, `dalvik.vm.dex2oat-Xmx=192m` (`device/amazon/duet/duet.mk`) is what lets that recompile run at all: with AOSP's 512m, dex2oat could not reserve its heap on the 2G/2G kernel (koa1-dev40) and apps ran on the JIT alone; from koa1-dev41 the apps compile (Kyobo eBook about 2 minutes, `quicken`).

## Two things read back from the report area

The stock side learns from the report area how far the last Android start got, and the installer decides from it instead of counting taps (`read_report` in `install.c`, 64 KB per tap):

| Read | Done |
|---|---|
| not a refusal; the last sample has `sys.boot_completed=1`; `ro.build.version.incremental=` is the system this entry installed; **the number is later than `compiling_after=`** | that start reached `boot_completed`, and the recompile happens in `updatePackagesIfNeeded()` before `systemReady()`, so it finished: clear `compiling=1` |
| a different number, and `preinit_stopped=` is a system image hash mismatch or a bad superblock | Android refused the image on disk: clear `system=ready`, show `REPAIR` and reinstall; the data image and `boot=` stay |
| a different number, `preinit_stopped=` something else | reinstalling cannot help; logged only |
| no report, wrong checksum, all zero, incomplete first line | nothing |

- **A handled report is not handled again**: `android=<number>` records how far this side got.
- **Clearing the notice asks whose start it was, not which start**: the report's `ro.build.version.incremental=` must be the installed system's. A count cannot answer "who did the work", and a single bit flip in the first line (outside the CRC) could raise a high-water mark beyond every honest report.
- **Identity cannot rule out an earlier start of the same version** (A, then B, then A again), so setting the notice seeds a lower bound `compiling_after=` into the report area itself (`duet_report_build_made`), from the **clock** (not below this build's time, not above 2^31), the one number on the device that only moves forward. When the area cannot be written, the lower bound falls back to the number in it, and the log says so.
- **Refusal and completion are judged separately**: missing a refusal is a permanent dead end while an extra one is one more reinstall; clearing late costs a glance while clearing early has someone press the power key mid-dexopt.
- **A report whose first-line magic is damaged is cleared**, judged by the file itself: with the magic put back, the first line parses and the body CRC32 matches the declared length (`duet_report_damaged_magic`). The magic is `DUET-REPORT-1`; an area written with another magic (an older build) is "not ours" and left alone, and deleting `android/report.bin` lets the next start make a new one.
- **Numbers are never taken from the log folders**, which rotate and may be deleted.

`installer/install/test_install.py` and `report-area` in `tools/run-tests.py` cover these rules.

## Diagnostics: the log folder is the diagnostic package

There is no "Android management" entry. Repair needs no choice (a refused image is reinstalled on the next tap), uninstalling is deleting the `android` folder and `documents/Readom.sh` (irreversible, so no one-tap button without confirmation), and the diagnostic package already exists: every tap writes `android/logs/<time>-<pid>/`, the last 5 kept, visible from a computer.

### What the folder holds

| File | Content |
|---|---|
| `launcher.log` | the entry script and helper: the machine checks, every installer step (`DUET_INSTALL …`, each `state` write as one line), the checks before the handover |
| `previous-kernel.txt` | the kernel log of the last Android run, filtered by the allow list |
| `android-report.txt` | the report of the last Android start from the report area, filtered line by line |
| `<stage>-before-kernel.txt`, `<stage>-after-kernel.txt` | kernel logs around the pre-handover suspend checks, filtered |
| `preflight-complete.txt` and others | the results of the pre-handover checks |
| `launcher-complete.txt`, `SHA256SUMS` | the helper's exit code; a hash of every file in the folder |

All of them are written by this project and record no device identity.

**Kernel logs pass an allow list only.** The stock kernel log can contain MAC addresses, Wi-Fi names and serial numbers; a deny list leaks the one spelling it did not think of. Only lines starting with this project's or a few known subsystems' prefixes are kept.

### Bringing back what happened while Android ran

- **The kernel log**: both kernels have lab126's `CONFIG_LAB126_PRINTK_BUFFER` with `log_pos_goal=0x8fff0000`, so Android's kernel log stays at a fixed physical address and the stock kernel publishes it as `/proc/printkbuf` after the return (raw ring, not in order). Each tap filters it into `previous-kernel.txt`.
- **User space through the report area**: Android writes its samples into the report area and the next tap filters them into `android-report.txt`. The report counts warnings and errors per component (`Errors()` in `device/amazon/duet/initcheck/BootReport.cpp`) instead of copying logcat, because what apps log belongs to the user.

logcat and tombstones stay in `data.img` (`tools/read-crash-from-data-image.sh` reads them).

### Log folders and the kernel log filter

Both are in `boot/launcher/userlog.c`, tested on the host (`user-log`).

- Each tap writes `/mnt/us/android/logs/<time>-<pid>/`; 5 are kept including this one.
- **Rotation** (`duet_logs_rotate`) only considers names of exactly the launcher's shape (`YYYYMMDDTHHMMSS-<pid>`), real directories holding only regular files; it never follows links or recurses; a failure to delete is not an error.
- **A folder being written is never deleted**: each tap takes a shared lock on its own folder (`duet_logs_hold`); rotation, inside the install lock, deletes only folders it can lock exclusively.
- **The allow list** (`ALLOW` in `userlog.c`): the suspend path (`PM:`, `suspend debug`, `add wake up`, `remove wake up`), USB (`otg udc vbus`, `fsl-usb2-udc`, `android_usb`, `g_android`), everything this project prints (`duet-`, except `duet-boot-report` in `DENY`), storage (`mmc0`, `mmcblk`, `sdhci`, `emmc`, `EXT3-fs`, `EXT4-fs`), the panel (`mxc_epdc`, `imx_epdc`), stock power events (`KERNEL: I pmic:`), kernel trouble (`Unable to handle kernel`, `Internal error`, `Kernel panic`, `Oops`, `BUG:`, `WARNING:`, `Backtrace:`, `watchdog` and their dumps), memory (`Out of memory`, `page allocation failure`).
- **A second gate** drops an allowed line that still contains a MAC address, 12 or more hex digits in a row, or `ssid`/`serial`/`command line`.
- **SELinux denials** are kept only for this project's domains (`scontext=u:r:duet_…`), with paths under `/dev`, `/sys`, `/proc` or `/system`; lines with `name=` are dropped (it could be a book's file name).
- **Left out on purpose**: `mmc1` (the Wi-Fi card's SDIO bus), `Code:` and `Process`.

A filtered file starts with `duet-kernel-log-filtered-v1 source=<source>` and ends with `kept=N left_out=N`. The in-memory log buffer is not filtered: the pre-handover checks compare unfiltered logs.

## Install screens

### How they are drawn

- **On screen** with the stock `eips -g picture -x -y -w waveform`, whose hash is checked against the firmware; simpler than driving the stock 3.0 kernel's EPDC.
- **At build time** (`screens/render_screens.py`, Pillow): every screen is laid out as an 8-bit grey bitmap, zstd-compressed into the helper; fonts are AOSP's Noto Sans CJK and Roboto, and only the rendered bitmaps ship.
- **On the device** (`install/screen.c`): bitmaps, a progress bar and digits are assembled into an uncompressed PNG in a private `/tmp` directory and drawn with one `eips -g`; the same area is drawn every time, so a short screen covers a long one.
- **Screens**: checking, downloading, verifying, install steps 1 and 2, repairing, preparing, booting, first start after an update, the error screens and "did not start".
- **Layout**: from (64, 176), 944 px wide, below the stock status bar; titles 52/40 px, body text 38 px (CJK) and 32 px (Latin), black on white; progress bar outline 2 px.
- **Refresh**: `eips -c` once on entering (one flash), then only changed pixels with GL16; a screen is redrawn when its percentage changed and at least 3 s passed.

### Tests

`install/test_screen.py`: every screen assembled by the C code is pixel for pixel the Python preview; the PNG decodes with Pillow and zlib with correct CRC and Adler-32. It runs in `tools/run-tests.py` when fonts and Pillow are present.

### The boot screen says what to do if Android does not start

When the framework keeps restarting the screen flashes and nothing can be shown, so the boot screen says it beforehand: a long unchanged screen is not a failure; on a failed start the Kindle usually restarts into its own system within minutes and no book is lost; otherwise hold the power key until the screen changes (up to about 40 s). Back in the library, tap again: a damaged system file is found and reinstalled by itself. `BOOT_UPGRADE` adds that installed apps are compiled for the new system first.

### The `BOOT` screen has two painters

The new kernel's display driver clears the panel when it starts, so what `eips` drew does not survive. `boot/handoff-init/make-start-picture.py` renders `BOOT` again from the same constants in `render_screens.py` into `boot/handoff-init/start-picture.h`, drawn by the handover program once the driver is loaded. When the text changes, rerun it with `--write`; `handoff-start-picture` in `tools/run-tests.py` fails otherwise.

## Recompiling apps after an update

Every build has a new fingerprint, and a changed boot image invalidates the apps' compiled code in `/data`. AOSP 8.1 (`PackageManagerService.updatePackagesIfNeeded`) compiles with `pm.dexopt.boot` (`verify`, no code), only on the first start with the new fingerprint, and skips apps unused for a week.

- `frameworks/base 0026`: apps in `/data` are checked on every start regardless of use; compiled code that still matches is skipped at once, and an interrupted compile finishes on the next start.
- `frameworks/base 0047`: these apps compile against their own usage profile with `pm.dexopt.ab-ota` (`speed-profile`).
- `frameworks/base 0051` (with `frameworks/native 0008`): apps without a profile use `quicken`.
- The compile runs before the system_server start watchdog, and dex2oat has `--no-watch-dog` (`dalvik.vm.dex2oat-flags` in `device/amazon/duet/system.prop`).

**Cost**: the first start after such an update waits for the compile, minutes per large app; the installer shows `BOOT_UPGRADE` when it knows the boot image changed. On the Oasis 1 this needs `dalvik.vm.dex2oat-Xmx=192m` (see above).

## On-device check `Android-Installer-Check.sh` (built by `probe/build_check.py`)

It measures the stock-system capabilities the installer and screens depend on without touching any existing file: it writes only its own folder `/mnt/us/android-check-<time>/`, deletes its temporary files and keeps `report.txt`; it records no device identity, network name or address (about 5 minutes, 64 MiB free).

| Check | How |
|---|---|
| Install screens | `eips -c` once, then two screens drawn by `screen.c` with the installer's `eips -g … -w gl16`, 8 s each; return codes recorded, a person looks |
| Network | HEAD requests with only the bundled certificates to a few sites; separates "the device's TLS is broken" from "this network cannot reach GitHub" |
| Download and resume | the installer's `curl` arguments on a 4 MB release file, SHA-256 checked; cut to 1 MB, resumed and checked again |
| Stock interfaces | battery, charging and Wi-Fi through `lipc`; screen saver held and restored |
| Unpacking | `duet-unpack` on a 64 MiB test image, time and memory before and after, then deleted |

### Results (readom's measurements on its original device, firmware 5.16.2.1.1; not repeated on the Oasis 1)

| Question | Result |
|---|---|
| Can the stock `eips -g` show an 8-bit grey PNG | **yes**, `rc=0`, 130–170 ms, `update_mode=PARTIAL, wave_mode=5` (the requested GL16) |
| Can the stock `curl` (OpenSSL 1.0.2q) with the bundled certificates reach GitHub | **yes**, `ssl_verify_result=0` |
| Download and resume | 1.35 MB/s; resume answered HTTP 206 and the SHA-256 matched |
| `lipc` and screen saver | read and restored correctly |
| `duet-unpack` | 64 MiB in 27 s (2.47 MB/s, mostly FAT writes); 8 MiB window enough |

`wave_mode=5` is the waveform `eips` **requested**, not one the kernel log confirmed as executed.

## Unknowns the probe measures

`probe/Android-Probe.sh` measures on the stock system whether the stock `curl` can download over TLS with a current certificate store, the download speed and Range support, whether the screen saver can be held off during installation, the user area's write and read speed, whether `eips` can show pictures, and the free space, battery, firmware version and memory. It records no serial number, MAC, network name or address and writes only under `/mnt/us/android-probe-<time>/`, deleting its temporary files afterwards.
