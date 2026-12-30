"""kernel-id.py IMAGE: GNU build id of a kernel image, as in /sys/kernel/notes."""
import gzip, re, sys

data = open(sys.argv[1], "rb").read()
if data[:2] == b"\x1f\x8b":
    data = gzip.decompress(data)
# The vDSOs inside the image have notes too; the kernel's own comes last.
notes = [data[m.end():m.end() + 20].hex() for m in re.finditer(rb"\x04\0\0\0\x14\0\0\0\x03\0\0\0GNU\0", data)]
if not notes:
    sys.exit("no build id")
print(notes[-1])
