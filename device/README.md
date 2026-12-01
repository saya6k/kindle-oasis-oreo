# Device tree

AOSP's convention: `device/<vendor>/<board>/`. There is one board here, `amazon/duet/`, the
Kindle Oasis 1. It shares the work with `../patches/`: **whatever can be written as "this
machine's own" goes here; only what cannot be done without changing AOSP itself becomes a patch
there**.

## Where to start reading

| File | What it is |
|---|---|
| `amazon/duet/vendorsetup.sh` | the two `lunch` combinations: `duet-user` (release) and `duet-userdebug` |
| `amazon/duet/AndroidProducts.mk` | one line, pointing at `duet.mk` |
| `amazon/duet/duet.mk` | **the product**: starts from AOSP's minimal `core_base.mk` and adds this port's packages, properties and overlays |
| `amazon/duet/BoardConfig.mk` | the board: armv7-a-neon / Cortex-A9, partitions, SELinux, kernel |
| `amazon/duet/system.prop` | properties that go into `build.prop`, each with the reason above it |
| `amazon/duet/manifest.xml` | the HIDL interfaces this machine declares |

The other directories follow what they are responsible for: display (`epdc`, `gralloc`,
`composer`), power and sleep (`power`, `sleep`, `health`, `fuelgauge`, `lights`), start
and self-checks (`preinit`, `initcheck`, `report`, `rootdir`, `verify`), interface and input
(`overlay`, `apps`, `launcher-icons`, `fonts`, `emoji`, `input`, `sensors`,
`kindle-assets`), security policy (`sepolicy`, `sepolicy-private`, `seccomp`). The design
records are readom's, in its [docs/design/](https://github.com/hbyxabc/readom/tree/1ff87b9/docs/design)
(taken on readom's original device), and are not repeated here.

**Two kinds of `tests`**: a module's own `tests/` (`epdc/tests`, `composer/tests`,
`health/tests` and so on) run **on the host**, are registered in `tools/run-tests.py` and run
every time. The ones under `amazon/duet/tests/` (`paneltest`, `displaybench`, `glesbench`,
`formatapp`, `reactor`) are **device modules that only run on the machine**: built with `mma`
and run by hand, **in no product's `PRODUCT_PACKAGES`, so never in a release image**.

## Two easy mistakes

- **Framework resources under `overlay/` only change values, never add names.** A new name
  changes `boot-*.art`/`.oat`/`.vdex`, invalidates the compiled code of every app in `/data`,
  and the first start after an upgrade recompiles everything. The comment right above an overlay
  entry is copied from AOSP verbatim, because `aapt2` copies it into `R.java`. See
  [../CONTRIBUTING.en.md](../CONTRIBUTING.en.md).
- **No device-specific data here.** The panel waveform, Wi-Fi calibration and MAC belong to each
  machine and are read from the stock system on every start (`../boot/devicedata/`). That is what
  makes the project publishable, and `tools/check-private-data.py` guards it.
