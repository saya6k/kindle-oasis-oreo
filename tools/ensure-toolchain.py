#!/usr/bin/env python3
"""Materialize a pinned compiler once; never rewrite files used by live builds.

googlesource regenerates +archive tarballs on every request, so the archive's own
bytes are not stable. What is pinned is the content: a digest over every file's
path, executable bit and SHA-256 and every symlink's target, the same for the
archive and for a git checkout of the pinned revision (--digest-dir prints it
for a checkout)."""
import hashlib
import json
import os
import sys
import tarfile
from pathlib import Path


def digest(entries):
    h = hashlib.sha256()
    for line in sorted(entries):
        h.update(line.encode() + b'\n')
    return h.hexdigest()


def tar_entries(tar):
    for m in tar.getmembers():
        name = os.path.normpath(m.name)
        if m.isfile():
            data = tar.extractfile(m).read()
            yield 'F %s %s %s' % (name, 'x' if m.mode & 0o111 else '-', hashlib.sha256(data).hexdigest())
        elif m.issym():
            yield 'L %s %s' % (name, m.linkname)


def dir_entries(root):
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d != '.git']
        for n in dirnames + filenames:
            p = Path(dirpath) / n
            rel = os.path.normpath(p.relative_to(root))
            if p.is_symlink():
                yield 'L %s %s' % (rel, os.readlink(p))
            elif p.is_file():
                yield 'F %s %s %s' % (rel, 'x' if os.stat(p).st_mode & 0o111 else '-', hashlib.sha256(p.read_bytes()).hexdigest())


if sys.argv[1:2] == ['--digest-dir']:
    print(digest(dir_entries(Path(sys.argv[2]))))
    sys.exit(0)

archive, target = map(Path, sys.argv[1:])
expected = json.loads(Path('/mnt/port/source-lock.json').read_text())['cross_compiler']['content_sha256']
with tarfile.open(archive) as tar:
    if digest(tar_entries(tar)) != expected:
        raise SystemExit('Compiler archive content does not match the pinned revision')
marker = target / '.duet-toolchain-content-sha256'
if marker.exists():
    if marker.read_text().strip() != expected:
        raise SystemExit('Existing compiler pin differs; choose a new toolchain directory.')
    sys.exit(0)
target.mkdir(parents=True, exist_ok=True)
populated = any(target.iterdir())
with tarfile.open(archive) as tar:
    for member in tar.getmembers():
        path = Path(member.name)
        if path.is_absolute() or '..' in path.parts:
            raise SystemExit('Unsafe compiler archive path')
        if member.issym() or member.islnk():
            link = Path(member.linkname)
            resolved = (target / path.parent / link).resolve()
            if target.resolve() not in resolved.parents:
                raise SystemExit('Compiler archive link leaves its tree')
        if member.isdev() or member.isfifo():
            raise SystemExit('Unexpected special compiler archive entry')
    if not populated:
        tar.extractall(target)
    # Adopt an existing project compiler only after verifying actual bytes and
    # symlinks. Verification is read-only even while another build is active.
    for member in tar.getmembers():
        path = target / member.name
        if member.isfile():
            if not path.is_file() or hashlib.sha256(path.read_bytes()).digest() != hashlib.sha256(tar.extractfile(member).read()).digest():
                raise SystemExit('Existing compiler file differs: ' + member.name)
        elif member.issym():
            if not path.is_symlink() or os.readlink(path) != member.linkname:
                raise SystemExit('Existing compiler symlink differs: ' + member.name)
marker.write_text(expected + '\n')
