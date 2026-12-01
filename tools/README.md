# Tools

Scripts for building, checking and testing. **Start with this one**:

```sh
python3 tools/run-tests.py --list     # what can run in this tree, what cannot, and why
python3 tools/run-tests.py            # run what can
```

`run-tests.py` is the one list: every test is registered either in it or in the `ELSEWHERE` table
of `tools/tests/test_every_test_runs.py` with what runs it. A test added without registering it
turns `every-test-runs` red.

What cannot run **is never shown as passed**; it is listed as `SKIP … needs <what>`. This matters
because "a check that is switched off but shows as passed" is the most expensive way these tools
can fail. When you add a check, ask: **what does it show when it is switched off?**

## By purpose

| Task | Scripts |
|---|---|
| Prepare the source tree, apply the patch series | `prepare-aosp-device.sh`, `verify-tree-matches-series.py` |
| Build and export the system image | `run-aosp-build-job.sh` (**always through it**), `build-aosp-system.sh`, `export-aosp-images.py`, `inspect-system-image.py` |
| Build everything for the Oasis | `build-duet.sh` (see [docs/build-environment.en.md](../docs/build-environment.en.md)) |
| Build kernels | `build-kernel.sh` (Readom's), `build-loader-stage-kernel.sh` (first stage of the QEMU fixture), `build-kernel-smoke.sh`, `make-test-kernel-config.py` |
| Fetch third-party prebuilts | `fetch-prebuilts.py` (by the hashes in `apps/prebuilts.json`) |
| Release | `make-release-keys.sh`, `collect-copyleft-sources.py` |
| Self-check on the device | `verify-device.sh` (runs on the device; items that need root are listed as such on a `user` image rather than passed; exit 0 means everything that can be asked on this image was asked and is right, 1 a failed check, 2 nothing wrong found but some items could not be checked) |
| Two for when something has gone wrong | `read-crash-from-data-image.sh` (when adb cannot reach the device: copies `data.img`, mounts it read-only and prints DropBox, tombstones and ANRs), `kindle-readonly-probe.sh` (runs on the stock Kindle system and collects hardware facts read-only) |
| Gates before publishing | `check-private-data.py` (serial numbers, Wi-Fi names, keys), `check-image-references.py`, `tests/test_doc_links.py` |
| Host tests | `tests/`, `kernel-smoke/`, `kernel-hardware/`, `aosp-*-smoke/`, `preinit-pack/`, `host-art/` |
| Charts | `panel-chart/` |

`git-hooks/pre-commit` runs the privacy check before a commit; how to install it is in
[CONTRIBUTING.en.md](../CONTRIBUTING.en.md).

## Two easy mistakes

- **Always build through `run-aosp-build-job.sh`** (or `build-duet.sh`, which calls it). Calling
  `build-aosp-system.sh` directly makes the export use another build's receipt; typing `make` in
  the chroot rebuilds the whole host toolchain, about two hours.
- **Do not feed compressed payloads to `check-private-data.py`.** Random bytes in a 190 MB zstd
  block hit the e-mail pattern; how to judge it is in
  [readom:docs/design/release-build.md](https://github.com/hbyxabc/readom/blob/1ff87b9/docs/design/release-build.md).
