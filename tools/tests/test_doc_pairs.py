#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""The documents that exist in two languages, held to each other.

The repository-level documents are written twice, once in Korean and once in
English, and nothing but this holds the two halves together. A sentence changed
on one side only -- a pointer added, a licence entry dropped, a status left
stale -- is not a typo, and it is caught by comparing the two halves rather than
by reading them. So:

  * the pairs are held to the same shape -- the same heading levels in the same
    order, the same number of table rows, bullets and code fences. Prose length
    differs between the languages and is not compared;
  * both halves point at the same documents, each in its own language: a pointer
    added on one side has to be added on the other;
  * no half points at the other language's copy of a document that exists in
    its own, except the deliberate pointer to its own counterpart.

Bare file names in prose (`duet.mk`, `userlog.c`) and paths into the AOSP tree
are not checked: they are shorthand, not links.
"""
import re
import sys
import traceback
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
# Korean, English.
STRICT = [('README.md', 'README.en.md'),
          ('CONTRIBUTING.md', 'CONTRIBUTING.en.md'),
          # The licence inventory. A published repository whose licence list
          # exists in one language only is a gap for the reader who most needs
          # it, so this one is held to the same shape as the rest.
          ('THIRD_PARTY.md', 'THIRD_PARTY.en.md'),
          ('docs/build-environment.md', 'docs/build-environment.en.md')]
PAIRS = STRICT
PAIRED = {name for pair in PAIRS for name in pair}

checks = 0
failures = []


def check(ok, what):
    global checks
    checks += 1
    if not ok:
        failures.append(what)


def shape(text):
    """What a translation has to keep: structure, not wording."""
    heads, rows, bullets, fences = [], 0, 0, 0
    for line in text.splitlines():
        if line.startswith('#'):
            heads.append(len(line) - len(line.lstrip('#')))
        elif line.startswith('|'):
            rows += 1
        elif re.match(r'(  )*- ', line):
            bullets += 1
        elif line.startswith('```'):
            fences += 1
    return heads, rows, bullets, fences


def doc_refs(path, text):
    """The paired documents this one points at, as repository paths.

    Only names that resolve to a document in this repository count; a bare
    `duet.mk` in prose does not.
    """
    out = set()
    for match in re.finditer(r'`([A-Za-z0-9_][A-Za-z0-9_./-]*\.md)`', text):
        ref = match.group(1)
        for candidate in (ref, 'docs/' + ref, 'docs/design/' + ref,
                          str(Path(path).parent / ref)):
            if candidate in PAIRED or (ROOT / candidate).is_file():
                out.add(candidate)
                break
    return out


def canonical(ref):
    """A document's name, whichever language it is in."""
    return ref[:-len('.en.md')] + '.md' if ref.endswith('.en.md') else ref


def counterpart(name):
    return name[:-len('.md')] + '.en.md' if not name.endswith('.en.md') \
        else name[:-len('.en.md')] + '.md'


def main():
    text = {}
    for name in sorted(PAIRED):
        path = ROOT / name
        check(path.is_file(), '%s is missing' % name)
        text[name] = path.read_text(encoding='utf-8') if path.is_file() else ''
        check(len(text[name]) > 500, '%s is empty or a stub' % name)

    for ko, en in STRICT:
        a, b = shape(text[ko]), shape(text[en])
        for value, label in zip(range(4),
                                ('heading levels', 'table rows', 'bullets',
                                 'code fences')):
            check(a[value] == b[value],
                  '%s and %s differ in %s: %s against %s. One side was '
                  'changed without the other'
                  % (ko, en, label, a[value] if value else len(a[0]),
                     b[value] if value else len(b[0])))

        # The same documents pointed at from both halves, each in its own
        # language. A reference to the pair's own counterpart is deliberate
        # ("English: README.en.md") and does not count as a document pointed at.
        refs = {}
        for name in (ko, en):
            refs[name] = {canonical(r) for r in doc_refs(name, text[name])
                          if canonical(r) != canonical(name)}
        only_ko = sorted(refs[ko] - refs[en])
        only_en = sorted(refs[en] - refs[ko])
        check(not only_ko and not only_en,
              '%s and %s do not point at the same documents: only the Korean '
              'points at %s, only the English at %s'
              % (ko, en, only_ko or 'nothing', only_en or 'nothing'))

    # Nobody sends a reader into the other language when their own exists.
    for name in sorted(PAIRED):
        own = counterpart(name)
        for ref in sorted(doc_refs(name, text[name])):
            if ref in PAIRED and ref != own and ref != name:
                check(ref.endswith('.en.md') == name.endswith('.en.md'),
                      '%s points at %s, the other language, although %s exists'
                      % (name, ref, counterpart(ref)))

    print('%d checks, %d failed (%d documents in %d pairs)'
          % (checks, len(failures), len(PAIRED), len(PAIRS)))
    for failure in failures:
        print('  FAIL %s' % failure)
    return 1 if failures else 0


if __name__ == '__main__':
    try:
        sys.exit(main())
    except Exception:  # noqa: BLE001 - any fault here is this test's answer
        print('0 checks, 1 failed')
        print('  FAIL the check itself stopped: %s'
              % traceback.format_exc().strip().replace('\n', ' | '))
        sys.exit(1)
