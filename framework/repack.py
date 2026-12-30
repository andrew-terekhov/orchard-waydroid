# Copy a jar, replacing one entry; stored entries (dex) stay stored and 4-byte aligned.
import sys, zipfile
src, dst, name, new = sys.argv[1:]
with zipfile.ZipFile(src) as i, zipfile.ZipFile(dst, "w") as o:
    for e in i.infolist():
        data = open(new, "rb").read() if e.filename == name else i.read(e)
        z = zipfile.ZipInfo(e.filename, e.date_time)
        z.compress_type = e.compress_type
        z.external_attr = e.external_attr
        if e.compress_type == 0:
            z.extra = b"\0" * (-(o.fp.tell() + 30 + len(e.filename)) % 4)
        o.writestr(z, data)
