#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""What a pull request may add, read from its diff alone.

A rule of CONTRIBUTING.md, checked where a person can miss it in a long file
list: no file the pull request adds or changes holds a NUL byte, except an
image (.png, .jpg, .jpeg, .webp, .pgm) that starts the way its format does -- a
name alone does not make a file an image. A kernel module, a firmware blob, a
panel waveform, an update package or a jailbreak is binary; images are the only
binary files a contributor has reason to send. The fonts the tree also holds
come from the maintainer.

Bytes are read from the objects, not judged by git's diff: a .gitattributes
in the same pull request decides what `git diff` calls text, and so cannot
decide what this calls binary.

What it does not do: tell an Amazon text file from ours, or hold against a
pull request that edits this file or the workflow that runs it -- for a pull
request GitHub runs the pull request's own copy of both. It catches mistakes;
the review reads the rest.

Usage: check-pr-scope.py BASE HEAD     (in the repository; exit 1 on a finding)
In CI, HEAD is the merge GitHub made and HEAD^1 the branch it merges into, so
the diff is exactly what merging would change.
"""
import re
import subprocess
import sys

IMAGES = ('.png', '.jpg', '.jpeg', '.webp', '.pgm')
# How each of those formats begins. WebP is a RIFF container with WEBP at byte 8.
IMAGE_START = (re.compile(rb'\x89PNG\r\n\x1a\n'), re.compile(rb'\xff\xd8\xff'),
               re.compile(rb'RIFF.{4}WEBP', re.S), re.compile(rb'P5\s'))


def git(*args, check=True):
    return subprocess.run(['git', *args], capture_output=True, check=check).stdout


def changes(base, head):
    """(status, new mode, new object, path) for every path the diff touches.

    --no-renames: a rename is a deletion and an addition, and both paths have
    to be allowed."""
    raw = git('diff', '--raw', '-z', '--no-renames', '--no-abbrev', base, head).split(b'\0')
    out = []
    for meta, path in zip(raw[0::2], raw[1::2]):
        if not meta:
            break
        _, new_mode, _, new_obj, status = meta.decode().lstrip(':').split(' ')
        out.append((status[0], new_mode, new_obj, path.decode('utf-8', 'surrogateescape')))
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    base, head = sys.argv[1:]
    touched = changes(base, head)
    binary = []

    for status, mode, obj, path in touched:
        if status == 'D':
            continue
        if mode == '160000':
            binary.append(path)
        elif mode in ('100644', '100755'):
            data = git('cat-file', 'blob', obj)
            if b'\0' in data and not (path.lower().endswith(IMAGES) and any(r.match(data) for r in IMAGE_START)):
                binary.append(path)

    print('%d path(s) changed' % len(touched))
    if binary:
        print('\n%d binary file(s) or submodule(s). Only images (%s) may come in a pull request; device '
              "data and Amazon's files never (CONTRIBUTING.md):"
              % (len(binary), ', '.join(IMAGES)))
        print(''.join('  %s\n' % p for p in binary), end='')
    return 1 if binary else 0


if __name__ == '__main__':
    sys.exit(main())
