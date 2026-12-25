"""Can every game on the cart still be reset over USB?

    python tools/tests/usb_reset.py [CART.chgame]      (default out/CHGame-Balls.chgame)

chgame upload resets a running game by opening its port at 1200 baud and
closing it (DTR off). Each program in the cart, both boards' of every game, is
booted here on a small RV32 interpreter, with registers that remember what was
written to them for its peripherals, until it puts itself on the USB bus. Then
its own USB interrupt is given the host's packets. At 1200 baud it must ask for
the bootloader and reset the chip; at 115200 it must carry on.
"""
import json
import struct
import sys
import zipfile
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

APP, RAM, USB, PFIC = 0x3000, 0x20000000, 0x40023400, 0xE000E000
USB_IRQ = 45                                    # USBFS_IRQn (ch32x035.h)
MAGIC = 0x43484742                              # CHGAME_BOOT_MAGIC (chgame_map.h)
M = 0xFFFFFFFF


class Reset(Exception):
    pass


def sx(v, b):
    return (v & ((1 << b) - 1)) - ((v >> (b - 1) & 1) << b)


class Chip:
    def __init__(self, image):
        self.flash = bytearray(b"\xff" * 0x10000)
        self.flash[APP:APP + len(image)] = image
        self.ram = bytearray(0x5000)
        self.io, self.x, self.csr, self.cache = {}, [0] * 32, {}, {}
        self.pc, self.steps, self.attached = APP, 0, False

    # memory: flash, SRAM, and registers that hold what was last written
    def load(self, a, n):
        if RAM <= a < RAM + 0x5000:
            return int.from_bytes(self.ram[a - RAM:a - RAM + n], "little")
        if a < 0x10000:
            return int.from_bytes(self.flash[a:a + n], "little")
        if a >> 16 == 0x1FFF:
            return 0x5A5A5A5A & ((1 << 8 * n) - 1)      # the chip's own serial number
        v = 0
        for k in range(n):
            v |= self.io.get(a + k, 0) << 8 * k
        return v

    def store(self, a, v, n):
        v &= (1 << 8 * n) - 1
        if RAM <= a < RAM + 0x5000:
            self.ram[a - RAM:a - RAM + n] = v.to_bytes(n, "little")
            return
        for k in range(n):
            self.io[a + k] = v >> 8 * k & 255
        if a == PFIC + 0x48 and v & 0x80 and v >> 16 == 0xBEEF:
            raise Reset
        if a == USB and v & 0x20:
            self.attached = True                        # the pull-up: on the bus

    def decode(self, pc):
        """-> (length, kind, rd, rs1, rs2, imm): compressed forms as their long ones."""
        w = self.load(pc, 4)
        if w & 3 == 3:
            op, rd, f3, r1, r2, f7 = w & 127, w >> 7 & 31, w >> 12 & 7, w >> 15 & 31, w >> 20 & 31, w >> 25
            i = sx(w >> 20, 12)
            if op == 0x37: return 4, "lui", rd, 0, 0, w & 0xFFFFF000
            if op == 0x17: return 4, "lui", rd, 0, 0, pc + (w & 0xFFFFF000) & M
            if op == 0x6F: return 4, "jal", rd, 0, 0, sx(w >> 31 << 20 | w & 0xFF000 | (w >> 20 & 1) << 11 | w >> 20 & 0x7FE, 21)
            if op == 0x67: return 4, "jalr", rd, r1, 0, i
            if op == 0x63: return 4, "b%d" % f3, 0, r1, r2, sx(w >> 31 << 12 | (w >> 7 & 1) << 11 | w >> 20 & 0x7E0 | w >> 7 & 0x1E, 13)
            if op == 0x03: return 4, "l%d" % f3, rd, r1, 0, i
            if op == 0x23: return 4, "s%d" % f3, 0, r1, r2, sx(f7 << 5 | rd, 12)
            if op == 0x13: return 4, "i%d" % (f3 + (8 if f3 == 5 and f7 & 32 else 0)), rd, r1, 0, i & 31 if f3 in (1, 5) else i
            if op == 0x33: return 4, ("m%d" % f3 if f7 == 1 else "r%d" % (f3 + (8 if f7 & 32 else 0))), rd, r1, r2, 0
            if op == 0x0F: return 4, "nop", 0, 0, 0, 0
            if op == 0x73: return (4, "csr%d" % f3, rd, r1, 0, w >> 20) if f3 else (4, "mret" if w == 0x30200073 else "nop", 0, 0, 0, 0)
            raise ValueError("instruction %08x at %x" % (w, pc))
        c = w & 0xFFFF
        q, f3, rd, r2, a, b = c & 3, c >> 13, c >> 7 & 31, c >> 2 & 31, 8 + (c >> 7 & 7), 8 + (c >> 2 & 7)
        i6 = sx(c >> 7 & 32 | r2, 6)
        if q == 0:
            if f3 == 0: return 2, "i0", b, 2, 0, c >> 7 & 0x30 | c >> 1 & 0x3C0 | c >> 4 & 4 | c >> 2 & 8
            u = c >> 7 & 0x38 | c >> 4 & 4 | c << 1 & 0x40
            if f3 == 2: return 2, "l2", b, a, 0, u
            if f3 == 6: return 2, "s2", 0, a, b, u
            u = c >> 12 & 1 | c >> 7 & 0x18 | c >> 4 & 6        # WCH's own: c.lbu, c.sb
            if f3 == 1: return 2, "l4", b, a, 0, u
            if f3 == 5: return 2, "s0", 0, a, b, u
        elif q == 1:
            if f3 in (1, 5):
                j = c >> 1 & 0x800 | c >> 7 & 0x10 | c >> 1 & 0x300 | c << 2 & 0x400 | c >> 1 & 0x40 | c << 1 & 0x80 | c >> 2 & 0xE | c << 3 & 0x20
                return 2, "jal", 1 if f3 == 1 else 0, 0, 0, sx(j, 12)
            if f3 == 0: return 2, "i0", rd, rd, 0, i6
            if f3 == 2: return 2, "i0", rd, 0, 0, i6
            if f3 == 3:
                if rd == 2: return 2, "i0", 2, 2, 0, sx(c >> 3 & 0x200 | c >> 2 & 0x10 | c << 1 & 0x40 | c << 4 & 0x180 | c << 3 & 0x20, 10)
                return 2, "lui", rd, 0, 0, i6 << 12 & M
            if f3 == 4:
                k = c >> 10 & 3
                if k == 3: return 2, ("r8", "r4", "r6", "r7")[c >> 5 & 3], a, a, b, 0
                return 2, ("i5", "i13", "i7")[k], a, a, 0, i6 if k == 2 else i6 & 31
            return 2, "b%d" % (f3 - 6), 0, a, 0, sx(c >> 4 & 0x100 | c >> 7 & 0x18 | c << 1 & 0xC0 | c >> 2 & 6 | c << 3 & 0x20, 9)
        else:
            if f3 == 0: return 2, "i1", rd, rd, 0, i6 & 31
            if f3 == 2: return 2, "l2", rd, 2, 0, c >> 7 & 0x20 | c >> 2 & 0x1C | c << 4 & 0xC0
            if f3 == 6: return 2, "s2", 0, 2, r2, c >> 7 & 0x3C | c >> 1 & 0xC0
            if f3 == 4:
                if r2: return 2, "r0", rd, rd if c & 0x1000 else 0, r2, 0
                return 2, "jalr", 1 if c & 0x1000 else 0, rd, 0, 0
            u = c >> 7 & 0x38 | c >> 4 & 6                      # WCH's own: c.lhu, c.sh
            if f3 == 1: return 2, "l5", b, a, 0, u
            if f3 == 5: return 2, "s1", 0, a, b, u
        raise ValueError("instruction %04x at %x" % (c, pc))

    def step(self):
        pc, x = self.pc, self.x
        t = self.cache.get(pc) if pc < 0x10000 else None
        if t is None:
            t = self.decode(pc)
            if pc < 0x10000:
                self.cache[pc] = t
        n, k, rd, r1, r2, i = t
        go, v, a, b, g = pc + n, None, x[r1], x[r2], k[0]
        if g == "i" or g == "r":
            o = int(k[1:])
            if g == "i":
                b = i & M
            if o == 0: v = a + b
            elif o == 8: v = a - b
            elif o == 1: v = a << (b & 31)
            elif o == 2: v = int(sx(a, 32) < sx(b, 32))
            elif o == 3: v = int(a < b)
            elif o == 4: v = a ^ b
            elif o == 5: v = a >> (b & 31)
            elif o == 13: v = sx(a, 32) >> (b & 31)
            elif o == 6: v = a | b
            else: v = a & b
        elif k == "lui": v = i
        elif k == "jal": v, go = pc + n, pc + i
        elif k == "jalr": v, go = pc + n, a + i & ~1 & M
        elif g == "l":
            o = int(k[1])
            v = self.load(a + i & M, 1 << (o & 3))
            if o < 2:
                v = sx(v, 8 << o)
        elif g == "s": self.store(a + i & M, b, 1 << int(k[1]))
        elif g == "b":
            o = int(k[1])
            if o in (4, 5): a, b = sx(a, 32), sx(b, 32)
            if (a == b if o < 2 else a < b) != bool(o & 1): go = pc + i
        elif g == "m" and k != "mret":
            o, s, u = int(k[1]), sx(a, 32), sx(b, 32)
            if o == 0: v = a * b
            elif o == 1: v = s * u >> 32
            elif o == 2: v = s * b >> 32
            elif o == 3: v = a * b >> 32
            elif o == 4: v = -1 if not b else int(abs(s) // abs(u)) * (1 if (s < 0) == (u < 0) else -1)
            elif o == 5: v = M if not b else a // b
            elif o == 6: v = s if not b else s - u * int(abs(s) // abs(u)) * (1 if (s < 0) == (u < 0) else -1)
            else: v = a if not b else a % b
        elif g == "c":
            o, v = int(k[3]), self.csr.get(i, 0)
            w = r1 if o & 4 else a
            self.csr[i] = w if o & 3 == 1 else v | w if o & 3 == 2 else v & ~w
        elif k == "mret": go = self.csr.get(0x341, 0)
        if v is not None and rd:
            x[rd] = v & M
        self.pc = go
        self.steps += 1

    def boot(self):
        """From the program's first instruction until it is on the USB bus."""
        seen = {}
        while not self.attached:
            pc = self.pc
            self.step()
            if self.pc < pc and pc - self.pc < 32:              # a short loop waiting for a ready flag
                seen[pc] = seen.get(pc, 0) + 1
                if seen[pc] in (60000, 60001):
                    raise RuntimeError("stuck at %x" % pc)
            if self.steps > 6_000_000:
                raise RuntimeError("never came up on USB")

    def interrupt(self, token, data=b""):
        """One packet: into the endpoint's buffer, then the program's own handler."""
        table = self.csr[0x305] & ~3
        assert self.load(PFIC + 0x100 + USB_IRQ // 32 * 4, 4) >> USB_IRQ % 32 & 1, "the USB interrupt is off"
        ep0 = self.load(USB + 0x10, 4)
        ep0 = ep0 if ep0 >= RAM else RAM + (ep0 & 0xFFFF)
        for k, d in enumerate(data):
            self.ram[ep0 - RAM + k] = d
        self.store(USB + 6, 2, 1)                               # INT_FG: a transfer
        self.store(USB + 7, token, 1)                           # INT_ST: its token, endpoint 0
        self.store(USB + 8, len(data), 4)                       # RX_LEN
        back = self.pc
        self.csr[0x341], self.pc = back, self.load(table + USB_IRQ * 4, 4)
        end = self.steps + 3_000_000
        while self.pc != back:
            self.step()
            if self.steps > end:
                raise RuntimeError("the USB interrupt did not return")

    def close_port(self, baud):
        """What the host sends to open the port at `baud`, then close it. -> did it reset?"""
        setup, out = 0x30, 0x00
        try:
            self.interrupt(setup, bytes([0x21, 0x22, 1, 0, 0, 0, 0, 0]))        # DTR on
            self.interrupt(setup, bytes([0x21, 0x20, 0, 0, 0, 0, 7, 0]))        # the line's coding ...
            self.interrupt(out, struct.pack("<IBBB", baud, 0, 0, 8))            # ... : this baud rate, 8N1
            self.interrupt(setup, bytes([0x21, 0x22, 0, 0, 0, 0, 0, 0]))        # DTR off
        except Reset:
            return struct.unpack_from("<II", self.ram, 0) == (MAGIC, ~MAGIC & M)
        return False


def check(job):
    name, image = job
    try:
        r = []
        for baud in (115200, 1200):
            c = Chip(image)
            c.boot()
            r.append(c.close_port(baud))
        return name, r == [False, True], "resets into the bootloader" if r == [False, True] else "115200: %s, 1200: %s" % tuple(r)
    except Exception as e:
        return name, False, "%s: %s" % (type(e).__name__, e)


def main():
    root = Path(__file__).resolve().parents[2]
    z = zipfile.ZipFile(sys.argv[1] if len(sys.argv) > 1 else root / "out" / "CHGame-Balls.chgame")
    info = json.loads(z.read("info.json"))
    jobs = [(n, z.read(n)) for n in sorted(z.namelist()) if n.endswith(".bin")]
    ok = True
    with ProcessPoolExecutor(8) as ex:
        for name, good, text in ex.map(check, jobs):
            ok &= good
            print(("ok    " if good else "FAIL  ") + name + ": " + text)
    games = {n.split("/")[0] for n, _ in jobs}
    both = all({g + "/rev0.bin", g + "/rev1.bin"} <= {n for n, _ in jobs} for g in games)
    print("%d games (the cart lists %d), %d programs, both boards for each: %s" % (
        len(games), len(info["games"]), len(jobs), "yes" if both else "NO"))
    return 0 if ok and both and len(games) == len(info["games"]) else 1


if __name__ == "__main__":
    sys.exit(main())
