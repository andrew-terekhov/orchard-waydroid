# Point a v015 boot-classpath-style profile at a rebuilt dex: replace its CRC in the dex file section.
import struct, sys, zlib
src, dst, old, new = sys.argv[1:]
b = open(src, "rb").read()
assert b[:8] == b"pro\x00015\x00"
n, = struct.unpack_from("<I", b, 8)
secs = [struct.unpack_from("<4I", b, 12 + 16 * i) for i in range(n)]
out = []; hits = 0
for t, off, size, infl in secs:
    d = b[off:off + size]
    if t == 0:
        raw = zlib.decompress(d) if infl else d
        o, w = struct.pack("<I", int(old, 16)), struct.pack("<I", int(new, 16))
        hits = raw.count(o); raw = raw.replace(o, w)
        d = zlib.compress(raw) if infl else raw
        infl = len(raw) if infl else 0
    out.append((t, d, infl))
assert hits == 1, hits
pos = 12 + 16 * n; head = b[:12]; body = b""
for t, d, infl in out:
    head += struct.pack("<4I", t, pos + len(body), len(d), infl); body += d
open(dst, "wb").write(head + body)
