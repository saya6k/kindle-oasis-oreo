#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Read the symbol table of a stock Kindle 3.0.35 kernel straight from its image.

A port needs the stock kernel's own function bodies (boot/profiles/*.json
stock_functions) and the symbols its modules link against, but a stock kernel
comes without System.map. Linux 3.0 keeps its symbol table in the image itself
(CONFIG_KALLSYMS, absolute addresses, no KALLSYMS_BASE_RELATIVE), so this reads
it from there: kallsyms_addresses, kallsyms_num_syms, kallsyms_names,
kallsyms_markers, kallsyms_token_table, kallsyms_token_index, in that order.

Usage:
  read-stock-kallsyms.py IMAGE                 print "address type name" for every symbol
  read-stock-kallsyms.py IMAGE --function NAME print the size (to the next symbol) and SHA-256 of NAME's body

IMAGE is the uncompressed kernel (Image), or a uImage/zImage whose gzip payload
is unpacked here. Device-derived input: run it on the device's own image and keep
only what it prints.
"""
import argparse, hashlib, struct, sys, zlib
from pathlib import Path

TEXT_BASE = 0x80008000


def load(path):
    data = path.read_bytes()
    if data[:4] == bytes.fromhex('27051956'):
        data = data[64:]
    if data[0x24:0x28] == bytes.fromhex('18286f01'):
        start = data.find(b'\x1f\x8b\x08')
        data = zlib.decompressobj(31).decompress(data[start:])
    return data


def token_table(image):
    # kallsyms_token_index is 256 strictly increasing u16 offsets starting at 0,
    # and it follows kallsyms_token_table, whose 256 NUL-terminated tokens end
    # right before it (up to alignment padding).
    for index in range(0, len(image) - 512, 2):
        if image[index] or image[index + 1]:
            continue
        v = struct.unpack_from('<256H', image, index)
        if not 1 < v[1] < 32 or any(not 1 < b - a < 64 for a, b in zip(v, v[1:])):
            continue
        for pad in range(0, 4):
            tail = index - pad
            if tail < 1 or image[tail - 1] != 0:
                continue
            last_len = image.rfind(b'\0', 0, tail - 1)
            table = last_len + 1 - v[255]
            if table < 0:
                continue
            if all(image[table + v[i] - 1] == 0 for i in range(1, 256)) and \
               all(image[table + v[i]] != 0 for i in range(256)):
                return table, v
    sys.exit('no kallsyms token table found')


def symbols(image):
    table, index = token_table(image)
    tokens = []
    for i in range(256):
        end = image.index(b'\0', table + index[i])
        tokens.append(image[table + index[i]:end].decode('latin-1'))
    # Walking back from the token table: kallsyms_markers (one u32 per 256
    # symbols, the first 0), kallsyms_names, kallsyms_num_syms and
    # kallsyms_addresses, each section aligned and so possibly padded.
    markers = table - 4
    while markers > 0 and struct.unpack_from('<I', image, markers)[0] != 0:
        markers -= 4
    count = (table - markers) // 4
    best = None
    for at in range(markers - 4, max(markers - 4000000, 4), -4):
        n = struct.unpack_from('<I', image, at)[0]
        if not 256 * (count - 1) < n <= 256 * count:
            continue
        off = at + 4
        while image[off] == 0 and off < at + 260:   # alignment padding; no name is empty
            off += 1
        first = off
        for _ in range(n):
            off += 1 + image[off]
            if off > markers:
                break
        if markers - 256 <= off <= markers:
            best = (at, n, first)
            break
    if not best:
        sys.exit('no kallsyms_num_syms found')
    at, n, names = best
    end = at
    while struct.unpack_from('<I', image, end - 4)[0] == 0:
        end -= 4
    start = end // 4 - n
    addresses = struct.unpack_from('<%dI' % n, image, start * 4)
    out, off = [], names
    for i in range(n):
        length = image[off]
        name = ''.join(tokens[t] for t in image[off + 1:off + 1 + length])
        off += 1 + length
        out.append((addresses[i], name[0], name[1:]))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('image', type=Path)
    ap.add_argument('--function', action='append', default=[])
    a = ap.parse_args()
    image = load(a.image)
    syms = symbols(image)
    if not a.function:
        for addr, kind, name in syms:
            print('%08x %s %s' % (addr, kind, name))
        return
    addrs = sorted({s[0] for s in syms})
    for want in a.function:
        found = [s for s in syms if s[2] == want and s[1] in 'tT']
        if len(found) != 1:
            sys.exit('%s: %d text symbols' % (want, len(found)))
        addr = found[0][0]
        nxt = next((x for x in addrs if x > addr), None)
        if nxt is None:
            sys.exit('%s: the last symbol; its size is not known' % want)
        body = image[addr - TEXT_BASE:nxt - TEXT_BASE]
        if not body or len(body) != nxt - addr:
            sys.exit('%s: no body in the image at %#x' % (want, addr))
        print('%s %#x bytes=%d sha256=%s' % (want, addr, len(body), hashlib.sha256(body).hexdigest()))


if __name__ == '__main__':
    main()
