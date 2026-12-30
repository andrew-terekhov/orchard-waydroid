#!/usr/bin/env python3
"""Announce chosen Android services on the LAN with the phone's own address.

mDNS does not cross Waydroid's NAT. This forwards matching questions from the LAN to
the container and the answers back, replacing the container's address. Everything else
(for example _adb._tcp) is dropped. No privileges needed.

usage: mdns-proxy.py LAN_INTERFACE BRIDGE_INTERFACE SERVICE_TYPE...
"""
import fcntl, select, socket, struct, sys, time

GROUP, PORT = "224.0.0.251", 5353
A, PTR, TXT, SRV = 1, 12, 16, 33
META = ("_services", "_dns-sd", "_udp", "local")


def address(iface):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        r = fcntl.ioctl(s, 0x8915, struct.pack("256s", iface.encode()[:15]))  # SIOCGIFADDR
    return r[20:24]


def open_socket(iface):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        s.setsockopt(socket.SOL_SOCKET, socket.SO_BINDTODEVICE, iface.encode())
        s.bind(("", PORT))
        me = address(iface)
        s.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, socket.inet_aton(GROUP) + me)
        s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, me)
        s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 255)
        s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_LOOP, 0)
    except OSError:
        s.close()
        raise
    return s


def read_name(d, o):
    labels, end, hops = [], None, 0
    while True:
        n = d[o]
        if n >= 0xC0:
            end = end or o + 2
            o = (n & 0x3F) << 8 | d[o + 1]
            hops += 1
            if hops > 20:
                raise ValueError("compression loop")
        elif n > 63:
            raise ValueError("bad label")
        elif n:
            if o + 1 + n > len(d):
                raise ValueError("truncated")
            labels.append(d[o + 1:o + 1 + n].decode("utf-8", "surrogateescape"))
            o += 1 + n
        else:
            return tuple(labels), end or o + 1


def write_name(labels):
    out = b""
    for x in labels:
        b = x.encode("utf-8", "surrogateescape")
        out += bytes([len(b)]) + b
    return out + b"\0"


def lower(name):
    return tuple(x.lower() for x in name)


class Proxy:
    def __init__(self, types):
        self.types = {tuple(t.lower().split(".")) + ("local",) for t in types}
        self.hosts = set()

    def wanted(self, name):
        n = lower(name)
        return n[-3:] in self.types or n in self.hosts

    def question(self, d):
        """LAN question to a container question, or None."""
        _, flags, qd = struct.unpack_from(">3H", d)
        if flags & 0x8000:
            return None
        o, out = 12, []
        for _ in range(qd):
            name, o = read_name(d, o)
            t, c = struct.unpack_from(">2H", d, o)
            o += 4
            if self.wanted(name) or lower(name) == META:
                out.append(write_name(name) + struct.pack(">2H", t, c & 0x7FFF))
        return struct.pack(">6H", 0, 0, len(out), 0, 0, 0) + b"".join(out) if out else None

    def answer(self, d, lan):
        """Container answer to a LAN answer, or None."""
        _, flags, qd, an, ns, ar = struct.unpack_from(">6H", d)
        if not flags & 0x8000:
            return None
        o, records = 12, []
        for _ in range(qd):
            o = read_name(d, o)[1] + 4
        for i in range(an + ns + ar):
            name, o = read_name(d, o)
            t, c, ttl, n = struct.unpack_from(">2HIH", d, o)
            o += 10
            if o + n > len(d):
                raise ValueError("truncated")
            if not an <= i < an + ns:
                records.append((i < an, name, t, c, ttl, o, n))
            o += n
        for _, name, t, _, _, at, _ in records:
            if t == SRV and self.wanted(name):
                self.hosts.add(lower(read_name(d, at + 6)[0]))
        main, extra = [], []
        for first, name, t, c, ttl, at, n in records:
            if not (self.wanted(name) or lower(name) == META):
                continue
            if t == PTR:
                target = read_name(d, at)[0]
                if not self.wanted(target):
                    continue
                data = write_name(target)
            elif t == SRV:
                data = d[at:at + 6] + write_name(read_name(d, at + 6)[0])
            elif t == TXT:
                data = d[at:at + n]
            elif t == A:
                data = lan
            else:  # AAAA and NSEC describe the container, which the LAN cannot reach
                continue
            r = write_name(name) + struct.pack(">2HIH", t, c, ttl, len(data)) + data
            (main if first else extra).append(r)
        if not main:
            return None
        return struct.pack(">6H", 0, 0x8400, 0, len(main), 0, len(extra)) + b"".join(main + extra)


def run(lan, bridge, types):
    proxy, socks, index = Proxy(types), {}, {}
    while True:
        # Waydroid recreates its bridge on every start: follow the interface index.
        for i in (lan, bridge):
            try:
                now = (socket.if_nametoindex(i), address(i))
                if index.get(i) != now:
                    if i in socks:
                        socks.pop(i).close()
                    index.pop(i, None)
                    socks[i] = open_socket(i)
                    index[i] = now
                    print(i, "ready", flush=True)
            except OSError:
                index.pop(i, None)
                if i in socks:
                    socks.pop(i).close()
        if len(socks) < 2:
            time.sleep(10)
            continue
        until = time.monotonic() + 15
        while (left := until - time.monotonic()) > 0:
            for s in select.select(list(socks.values()), [], [], left)[0]:
                try:
                    d = s.recv(9000)
                    if s is socks[lan]:
                        out, to = proxy.question(d), socks[bridge]
                    else:
                        out, to = proxy.answer(d, address(lan)), socks[lan]
                    if out:
                        to.sendto(out, (GROUP, PORT))
                except (ValueError, IndexError, struct.error):
                    pass
                except OSError:
                    until = 0  # an interface went away: look again
                    time.sleep(1)


if __name__ == "__main__":
    if len(sys.argv) < 4:
        sys.exit(__doc__)
    run(sys.argv[1], sys.argv[2], sys.argv[3:])
