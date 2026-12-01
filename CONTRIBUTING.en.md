# Contributing

한국어: [CONTRIBUTING.md](CONTRIBUTING.md)

This repository is about the Kindle Oasis 1 (duet) only. Issues and pull requests may be written in Korean or English.

## Build environment

- Builds run in readom's build VM: x86-64 Ubuntu 22.04, host name `lima-duet`, user `builder`, this repository at `/mnt/port`, results in `/mnt/build-share`, the AOSP tree in `/home/builder/android-src`. `tools/vm.sh` makes the VM. The whole recipe for a container from nothing (inputs, AOSP, chroot, signing keys, the stock kernel tree) is in [docs/build-environment.en.md](docs/build-environment.en.md).
- An x86-64 Linux container that reproduces those paths and the host name works too. The build scripts check the host name and the user.
- The whole build is one command, `tools/build-duet.sh VERSION [user]`: the duet kernel, the AOSP system, the export, the installer payload, the installer screens and `Readom.sh`.

## Tests

- After a change, run `python3 tools/run-tests.py` on Linux. On macOS the C tests' ASan does not work, so use a Linux container (`python:3.12` or similar).
- CI (`.github/workflows/tests.yml`) runs `python3 tools/run-tests.py --cc gcc --cxx g++ --zstd-archive …` and `reuse lint` on every push and pull request.
- Tests that need the build VM, a built image or the device are skipped, and the list says what each one needs.
- A new test file has to be registered in `tools/run-tests.py` (`every-test-runs` checks).
- The documents come in Korean and English pairs (`README.en.md`, `CONTRIBUTING.en.md`, `THIRD_PARTY.en.md`); change both halves together (`doc-pairs` compares their structure).

## Private data

- Values that differ from device to device (serial numbers, MACs, Wi-Fi names, waveforms, calibration), Amazon's files and signing keys never go into the repository. They are taken from the owner's device at install time or made at run time.
- Images are the only binary files a pull request may add. CI checks with `tools/check-pr-scope.py`.
- `tools/check-private-data.py` checks the files that would be published (it is part of the tests). To run it before each commit: `git config core.hooksPath tools/git-hooks`.

## Patches

- `patches/<project>/NNNN-*.patch` are diffs against the pinned AOSP and kernel trees, applied in order by the build through `tools/apply-patch-series.py`. Changing a patch that was already applied means starting that project from a fresh source tree.
- Above the body of a patch, write prose saying **why** the change is made and what it rests on.
- When overlaying a `frameworks/base` resource, change values and never add names. A new name changes `R.java`, which changes the boot image, and every application in `/data` is then compiled again.
- A patch whose description says it had not been run on the device yet has a row in `patches/VERIFICATION.md`; when it has been checked on the device, update that row (`patch-verification` keeps the two in step).
