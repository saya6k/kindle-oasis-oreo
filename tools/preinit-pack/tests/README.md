# Regression checks for the ramdisk verifier and the file mapper

The ramdisk reading and verification library (`pack.py`) is tested from the repository root:

```sh
python3 -m unittest discover -s tools/preinit-pack/tests -v
```

The multi-extent regression calls the production `TestFileMapper.h` and supplies only file metadata, FIBMAP and device-mapper replies at the system-call boundary. Mappings are queried per FAT cluster (the first and last sector of each cluster, which must be contiguous). It checks a single extent, accepting `DUET_FILEMAP_MAX_EXTENTS` (4096) extents and refusing one more, overlaps of every kind, invalid cluster sizes, non-contiguous clusters, a short last cluster, 512 B and 64 KiB clusters, each of the three files' (system image, data image, report area) name, uuid, minor number and write permission, a missing report area being acceptable but a present one being checked at exactly 64 KiB, and damaged reply lengths and offsets.

It is registered in `tools/run-tests.py` (`file-mapper`, Linux only), so the whole suite runs it:

```sh
python3 tools/run-tests.py
```

It prints `MULTIEXTENT_GUARD_TEST_PASS checks=<n>` and exits 0. It does not replace the old kernel's real device-mapper behaviour, the full ARM flow or a whole-disk write check, which are verified on the device.
