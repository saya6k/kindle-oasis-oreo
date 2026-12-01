#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""tools/check-pr-scope.py, on pull requests made for it in a repository of its own.

Each case is a base commit and one commit on top. The cases that must be
refused are as many as the ones that must pass: a check that only ever said yes
would pass the second half by itself.
"""
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CHECK = ROOT / 'tools/check-pr-scope.py'

BASE = {
    'device/amazon/duet/BoardConfig.mk': 'TARGET_ARCH := arm\n',
    'img/a.png': b'\x89PNG\r\n\x1a\n\0\0',
    'device/amazon/duet/apps/dict.dat': b'\0\1\2',
    'README.md': 'readme\n',
}


# A repository of the test's own: no identity or setting of the machine's leaks in.
ENV = dict(os.environ, GIT_AUTHOR_NAME='t', GIT_AUTHOR_EMAIL='t@t', GIT_COMMITTER_NAME='t',
           GIT_COMMITTER_EMAIL='t@t', GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM='1')


def git(repo, *args):
    return subprocess.run(['git', '-C', str(repo), *args], capture_output=True, check=True, text=True,
                          env=ENV).stdout


class Symlink(str):
    """A symbolic link to this target."""


class Gitlink(str):
    """A submodule entry pointing at this commit."""


def write(repo, files):
    for name, content in files.items():
        path = repo / name
        if content is None:
            path.unlink()
            continue
        path.parent.mkdir(parents=True, exist_ok=True)
        if path.is_symlink() or path.exists():
            path.unlink()
        if isinstance(content, Gitlink):
            continue
        if isinstance(content, Symlink):
            path.symlink_to(content)
        elif isinstance(content, bytes):
            path.write_bytes(content)
        else:
            path.write_text(content)


class PullRequestScope(unittest.TestCase):
    def check(self, change, base_extra=None):
        """Exit status and output of the check for one commit on top of BASE."""
        with tempfile.TemporaryDirectory() as tmp:
            repo = Path(tmp)
            git(repo, 'init', '-q')
            write(repo, dict(BASE, **(base_extra or {})))
            git(repo, 'add', '-A')
            git(repo, 'commit', '-qm', 'base')
            write(repo, change)
            git(repo, 'add', '-A')
            for name, content in change.items():
                if isinstance(content, Gitlink):
                    git(repo, 'update-index', '--add', '--cacheinfo', '160000,%s,%s' % (content, name))
            git(repo, 'commit', '-qm', 'pull request')
            run = subprocess.run([sys.executable, str(CHECK), 'HEAD^1', 'HEAD'], cwd=repo,
                                 capture_output=True, text=True, env=ENV)
            return run.returncode, run.stdout + run.stderr

    def passes(self, change, base_extra=None):
        code, out = self.check(change, base_extra)
        self.assertEqual(code, 0, out)
        return out

    def refused(self, change, *mentions, base_extra=None):
        code, out = self.check(change, base_extra)
        self.assertEqual(code, 1, out)
        for text in mentions:
            self.assertIn(text, out)
        return out

    # What has to pass.

    def test_text_change(self):
        out = self.passes({'device/amazon/duet/BoardConfig.mk': 'TARGET_ARCH := arm64\n', 'README.md': 'x\n'})
        self.assertIn('2 path(s) changed', out)

    def test_images_and_deleted_binaries(self):
        self.passes({'img/b.webp': b'RIFF\0\0\0\0WEBP', 'device/amazon/duet/apps/dict.dat': None})

    # What has to be refused.

    def test_binary_in_any_pull_request(self):
        self.refused({'device/amazon/duet/modules/x.ko': b'\x7fELF\1\1\1\0'}, '1 binary file(s)', 'x.ko')

    def test_binary_inside_a_device_directory(self):
        self.refused({'device/amazon/duet/waveform.wbf': b'\0\1\2\3'}, '1 binary file(s)', 'waveform.wbf')

    def test_gitattributes_does_not_make_a_binary_text(self):
        self.refused({'.gitattributes': '*.bin diff\n', 'fw.bin': b'abc\0def'}, '1 binary file(s)', 'fw.bin')

    def test_link_turned_into_a_binary(self):
        self.refused({'device/amazon/duet/firmware': b'\x7fELF\1\1\1\0'}, '1 binary file(s)', 'firmware',
                     base_extra={'device/amazon/duet/firmware': Symlink('BoardConfig.mk')})

    def test_submodule(self):
        self.refused({'vendor/blobs': Gitlink('1' * 40)}, '1 binary file(s) or submodule(s)', 'vendor/blobs')

    def test_binary_named_as_an_image(self):
        self.refused({'img/c.png': b'\x7fELF\1\1\1\0'}, '1 binary file(s)', 'c.png')

    def test_renamed_binary_is_still_binary(self):
        self.refused({'device/amazon/duet/apps/dict.dat': None, 'dict.bin': b'\0\1\2'}, '1 binary file(s)', 'dict.bin')


if __name__ == '__main__':
    unittest.main()
