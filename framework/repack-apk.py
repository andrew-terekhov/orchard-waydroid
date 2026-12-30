# Copy an APK with one stored entry replaced. The signing block stays: Android reads the certificate of a system app from it
# (and does not check the contents). The new data goes right before the block, the old data stays as a gap.
import struct, sys, zlib
src, dst, name, new = sys.argv[1:]
b = open(src, "rb").read(); data = open(new, "rb").read(); name = name.encode()
eocd = b.rindex(b"PK\5\6"); count, size, cd = struct.unpack_from("<HII", b, eocd + 10)
assert b[cd - 16:cd] == b"APK Sig Block 42"
block = cd - 8 - struct.unpack_from("<Q", b, cd - 24)[0]
crc = zlib.crc32(data)
pad = -(block + 30 + len(name)) % 4096
pad += 4096 if 0 < pad < 4 else 0
extra = struct.pack("<HH", 0xD935, pad - 4) + bytes(pad - 4) if pad else b""  # the extra field zipalign writes
central = bytearray(b[cd:cd + size]); p = hits = 0
for _ in range(count):
    n, e, c = struct.unpack_from("<3H", central, p + 28)
    if central[p + 46:p + 46 + n] == name:
        assert struct.unpack_from("<H", central, p + 10)[0] == 0, "not a stored entry"
        version, flags, method, time, date = struct.unpack_from("<5H", central, p + 6)  # the local header must say the same
        local = struct.pack("<4s5H3I2H", b"PK\3\4", version, flags, method, time, date, crc, len(data), len(data), len(name), len(extra)) + name + extra
        struct.pack_into("<3I", central, p + 16, crc, len(data), len(data)); struct.pack_into("<I", central, p + 42, block); hits += 1
    p += 46 + n + e + c
assert hits == 1 and p == size
out = b[:block] + local + data + b[block:cd]
tail = bytearray(b[eocd:]); struct.pack_into("<I", tail, 16, len(out))
open(dst, "wb").write(out + central + tail)
