#!/usr/bin/env python3
"""The pictures of the lanes that tests/guide.cpp wrote (src/lanes.h), read as a strict reader does: every length, sum and point.
usage: lanes.py folder"""
import struct, sys, zlib
LANES = [[(64, 0), (1, 0), (5, 4), (6, 6)], [(1, 1)], None, None, [(1, 1), (1, 1), (1, 0)]]
for k, road in enumerate(LANES):
    b = open(f'{sys.argv[1]}/lanes-{k}.png', 'rb').read(); assert b[:8] == b'\x89PNG\r\n\x1a\n'
    at, parts = 8, []
    while at < len(b):
        n, = struct.unpack('>I', b[at:at+4]); body = b[at+4:at+8+n]; assert struct.unpack('>I', b[at+8+n:at+12+n])[0] == zlib.crc32(body)
        parts.append((body[:4], body[4:])); at += 12+n
    assert at == len(b) and [p[0] for p in parts] == [b'IHDR', b'IDAT', b'IEND']
    wide, high = struct.unpack('>II', parts[0][1][:8]); assert parts[0][1][8:] == bytes([8, 6, 0, 0, 0]) and wide <= 417 and high == 48 and not wide % 52
    z = zlib.decompressobj(); data = z.decompress(parts[1][1]); assert z.eof and not z.unused_data and len(data) == (wide*4+1)*high
    rows = [data[y*(wide*4+1):(y+1)*(wide*4+1)] for y in range(high)]; assert not any(r[0] for r in rows)
    assert all(r[i+1:i+4] == (b'\xff'*3 if r[i+4] else bytes(3)) for r in rows for i in range(0, wide*4, 4))
    for i, (all_, lit) in enumerate(road or []):
        cell = [r[1+(i*52+2)*4:1+(i*52+50)*4][3::4] for r in rows]; assert max(map(max, cell)) == (255 if lit else 90), (k, i)
        left, right = (sum(sum(c[x] for x in side) for c in cell[:36]) for side in (range(0, 20), range(28, 48)))
        assert (left > 2*right) if all_ & 0xe0 else (right > 2*left) if all_ & 0x0e else abs(left-right) < 200, (k, i, left, right)
    print(k, wide, 'x', high, len(b), 'bytes')
print('OK')
