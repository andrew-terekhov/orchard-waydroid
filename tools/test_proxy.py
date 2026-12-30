"""Offline check of mdns-proxy.py: python3 test_proxy.py"""
import os, runpy, struct

m = runpy.run_path(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../installer/files/mdns-proxy.py"), run_name="x")
name = lambda s: m["write_name"](tuple(s.split(".")))
rec = lambda n, t, d: name(n) + struct.pack(">2HIH", t, 0x8001, 120, len(d)) + d
ask = lambda n: struct.pack(">6H", 0, 0, 1, 0, 0, 0) + name(n) + struct.pack(">2H", 12, 0x8001)
ANDROID, PHONE = bytes([192, 168, 240, 112]), bytes([192, 168, 10, 119])

p = m["Proxy"](["_airplay._tcp", "_raop._tcp"])
assert p.question(ask("_airplay._tcp.local"))
assert p.question(ask("_adb._tcp.local")) is None
assert p.question(ask("h.local")) is None
records = [
    rec("_airplay._tcp.local", 12, name("X._airplay._tcp.local")),
    rec("X._airplay._tcp.local", 33, struct.pack(">3H", 0, 0, 7000) + name("h.local")),
    rec("h.local", 1, ANDROID),
    rec("h.local", 28, b"\xfe\x80" + bytes(14)),
    rec("_adb._tcp.local", 12, name("Y._adb._tcp.local")),
]
out = p.answer(struct.pack(">6H", 0, 0x8400, 0, len(records), 0, 0) + b"".join(records), PHONE)
assert struct.unpack_from(">6H", out) == (0, 0x8400, 0, 3, 0, 0)
assert PHONE in out and ANDROID not in out and b"_adb" not in out and b"\xfe\x80" not in out
assert p.question(ask("h.local"))
print("ok")
