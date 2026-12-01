# Patch series

This project does not fork upstream. Every change to the kernel and to AOSP is a patch here,
grouped by project and numbered. The reason is publishing itself: a reader must be able to see
what this project changed relative to AOSP 8.1_r81 and Amazon's Linux 3.0.35, and a fork cannot
answer that.

```
projects.txt                    AOSP project path -> patch directory, in the order they apply
0001-timeconst-current-perl.patch  the build host's perl is too new for a kernel script
android-core/                   the kernel (Linux 3.0.35, Amazon's 5.16.2.1.1 GPL source)
test-kernel/                    the kernel for the QEMU fixtures only
backports-4.4.2/                cfg80211 and brcmfmac for the Oasis's Wi-Fi
aosp-<project>/                 patches for that AOSP project, matching projects.txt
```

`projects.txt` is **the one list**: `tools/prepare-aosp-device.sh` applies in its order and
`tools/export-aosp-images.py` checks each project's ledger against it. To add a project, change
it first.

## A rule you have to know: the ledger only grows

Each source tree has a `.duet-applied-patches.json` (in the source tree, not in this repository)
recording which patches were applied, in order. It **only grows**:

- Adding a patch at the **end** of a series: just run the build again.
- Changing a patch that was already applied, or inserting one in the **middle**: the ledger's
  prefix no longer matches and the script refuses before applying anything. **Start a fresh source
  tree** and apply the whole series from the beginning (for the kernel: delete
  `/home/builder/duet-build/linux-android-core`).

This is intended: what state a source tree is in must follow from the series itself, not from
someone's memory of what was applied by hand. `tools/verify-tree-matches-series.py` checks it.

## Conventions for writing a patch

- The header says **why**, not only what. Cite the upstream commit's SHA when there is one, and say
  whether it is the same change.
- A kernel patch backported from upstream gets a `*-source-provenance.json` with its origin, the
  hashes checked and how the local version differs.
- Touching AOSP framework resources follows two rules (**change values, never add names**; no
  comment written right above an overlay entry); the reasons are in
  [CONTRIBUTING.en.md](../CONTRIBUTING.en.md). Breaking the first changes resource IDs, hence the
  boot image, and every app in `/data` has to be compiled again after an upgrade.
- A patch that says it was not run on the device has a row in `VERIFICATION.md`; update the row
  when it has been checked on the Oasis.
- `tools/tests/test_patch_series.py` (`patch-series` in the suite) checks the series: numbering,
  `projects.txt` against the directories, and that every patch applies cleanly.
