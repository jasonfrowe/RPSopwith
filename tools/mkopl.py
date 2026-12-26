#!/usr/bin/env python3
"""Packs a VGM of OPL2 writes for src/music.c, which has little time for each frame.

Out: the loop's offset (32 bits), then for each frame with something to do: frames since the last (1-255), how many writes
(0-127), and that many (register, value). A wait of 0 ends it.

Usage: mkopl.py in.vgm out.bin
"""
import struct
import sys


def main():
    v = open(sys.argv[1], "rb").read()
    assert v[:4] == b"Vgm "
    u32 = lambda a: struct.unpack_from("<I", v, a)[0]
    at, loop = 0x34 + u32(0x34), 0x1C + u32(0x1C) if u32(0x1C) else None
    out, wait, owed, writes, loop_at, late = bytearray(4), 0, 0, [], None, 0

    def flush():
        nonlocal wait, writes
        while wait > 255:
            out.extend((255, 0))
            wait -= 255
        while writes:
            out.extend((wait, min(len(writes), 127)))
            for r in writes[:127]:
                out.extend(r)
            writes, wait = writes[127:], 1
        # wait counts from here
    first = True
    while True:
        if at == loop:
            if not first:
                writes = writes or [(0x01, 0x20)]
                flush()
                late, wait, first = 1, 0, True        # what's at the loop comes a frame after; the last wait is a frame less
            loop_at = len(out)
        c = v[at]
        if c == 0x5A:
            if not writes and first:
                wait, first = max(wait, 1), False
            writes.append((v[at + 1], v[at + 2]))
            at += 3
            continue
        if c == 0x66:
            break
        if c == 0x61:
            n = v[at + 1] | v[at + 2] << 8
            at += 3
        elif c == 0x62:
            n, at = 735, at + 1
        elif 0x70 <= c <= 0x7F:
            n, at = c - 0x6F, at + 1
        else:
            sys.exit(f"{sys.argv[1]}: command {c:02x}")
        if writes:
            flush()
            wait = 0
        owed += n
        wait += owed // 735
        owed %= 735
    if writes or wait:
        writes = writes or [(0x01, 0x20)]           # the last wait needs something to wait for
        wait = max(wait - late, 1)
        flush()
    out.append(0)
    struct.pack_into("<I", out, 0, loop_at or 4)
    open(sys.argv[2], "wb").write(out)


if __name__ == "__main__":
    main()
