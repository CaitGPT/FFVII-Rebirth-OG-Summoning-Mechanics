"""Offline check of the OG Summoning Mechanics native part (native/src/sites.hpp, option_sites.hpp) against game
executables.

    python tools/check_patterns.py <ff7rebirth_.exe> [<another exe> ...] [--expect-steam]

Reads each file only (no game is started). Counts every pattern's matches in .text, then runs the same derivations
and checks as Sites::Resolve, and prints what the mod would find on that build, or why it would stay off.
--expect-steam also compares the first file with the addresses found by hand on Steam 1.005 (2026-12-20).
Also checks the summon gauge (Sites::ResolveGauge) and the HUD summon bar (Sites::ResolveBar, and on the file what
Sites::CheckMachine checks in the game). For the options' patterns (option_sites.hpp) it only counts the matches;
tests/sites_test.cpp runs their resolvers. Exit code 0 when every file resolves.
"""
import pathlib, re, struct, sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SRC = (ROOT / "native" / "src" / "sites.hpp").read_text(encoding="utf-8")
PATTERNS = dict(re.findall(r'\{"(\w+)",\s*"([0-9A-F? ]+)"\}', SRC))
GAUGE = {k: PATTERNS.pop(k) for k in ("GaugeFill", "GaugeFull")}
BAR = {k: PATTERNS.pop(k) for k in ("BarAppeared", "BarEnded", "BarManager", "BarAppearedEntry")}
OPTIONS = dict(re.findall(r'\{"(\w+)",\s*"([0-9A-F? ]+)"\}',
                          (ROOT / "native" / "src" / "option_sites.hpp").read_text(encoding="utf-8")))
SUB = dict(re.findall(r'constexpr const char\* (\w+) = "([0-9A-F? ]+)";', SRC))

# Found by hand on Steam 1.005 (ff7rebirth_.exe 124,317,952 bytes), image base 0x140000000.
STEAM = {
    "timeUp": 0x140EB1BC0, "tick": 0x140EB32BC, "dispatcher": 0x140EB30E4, "requestReturn": 0x1417FE204,
    "setBehavior": 0x1417FEA84, "summonerDown": 0x140BFC480, "partyDown": 0x140EB1B04, "appearFinished": 0x1417FEBB8,
    "offState": 0xBD0, "offPrev": 0xBD1, "offTime": 0xC30, "offFrozen": 0xC44, "offReason": 0xD70,
    "offSpec": 0xBE0, "offSpecType": 0xD9, "offUltBegun": 0xD5C, "offAppeared": 0xC48, "timeUpSlot": 0xB80,
}
STEAM_BAR = {"global": 0x1491D8470, "inner": 8, "modeOff": 0x2C, "modeBar": 7, "machineBar": 0x38, "called": 14,
             "appeared": 15, "ended": 2, "out": 16, "appearedEntry": 0x140838B80, "show": 0x140837870,
             "shownFlag": 0x148F322D5, "setBar": 0x1408378CC, "hide": 0x14096A3F0}
STEAM_GAUGE = {"fill": 0x140B98118, "global": 0x1491D8478, "offPoints": 0xA0, "offMax": 0xA4, "offRate": 0xA8,
               "offCount": 0xAC}


def regex(pattern):
    return re.compile(b"".join(b"." if t == "??" else re.escape(bytes([int(t, 16)])) for t in pattern.split()), re.DOTALL)


class Exe:
    def __init__(self, path):
        self.data = pathlib.Path(path).read_bytes()
        d = self.data
        pe = struct.unpack_from("<I", d, 0x3C)[0]
        n = struct.unpack_from("<H", d, pe + 6)[0]
        opt = struct.unpack_from("<H", d, pe + 20)[0]
        self.base = struct.unpack_from("<Q", d, pe + 24 + 24)[0]
        self.sections = []
        for i in range(n):
            name, vs, va, rs, raw = struct.unpack_from("<8sIIII", d, pe + 24 + opt + i * 40)
            self.sections.append((name.rstrip(b"\0"), va, vs, raw, rs))
            if name.rstrip(b"\0") == b".text":
                self.text_va, self.text = va, d[raw:raw + min(vs, rs)]

    def read(self, va, n):
        rva = va - self.base
        for name, sva, vs, raw, rs in self.sections:
            if sva <= rva < sva + rs:
                return self.data[raw + rva - sva: raw + rva - sva + n]
        return b""

    def unique(self, pattern):
        hits = [m.start() for m in regex(pattern).finditer(self.text)]
        return (self.base + self.text_va + hits[0] if len(hits) == 1 else None), len(hits)

    def first_in(self, va, span, pattern):
        m = regex(pattern).search(self.read(va, span))
        return va + m.start() if m else None

    def u32(self, va):
        return struct.unpack("<I", self.read(va, 4))[0]

    def rel32(self, insn, disp_at, length):
        return insn + length + struct.unpack("<i", self.read(insn + disp_at, 4))[0]


def resolve(x):
    """The same steps as Sites::Resolve. Returns (found dict, '' or why not)."""
    f, at, counts = {}, {}, {}
    for name, pat in PATTERNS.items():
        at[name], counts[name] = x.unique(pat)
    missing = [f"{n} ({counts[n]} matches)" for n in PATTERNS if at[n] is None and n != "AppearFinished"]
    f["counts"] = counts
    if missing:
        return f, "pattern " + ", ".join(missing)
    t = f["timeUp"] = at["TimeUp"]
    f["offSpec"], f["offReason"], f["offSpecType"] = x.u32(t + 73), x.u32(t + 83), x.u32(t + 120)
    c = x.first_in(t, 0x100, SUB["TimeUpConds"])
    if c is None:
        return f, "TimeUp: the summoner checks are not where expected"
    f["offFrozen"] = x.u32(c + 3)
    f["summonerDown"], f["partyDown"] = x.rel32(c + 7, 1, 5), x.rel32(c + 14, 1, 5)
    f["offTime"] = x.u32(c + 35)
    k = x.first_in(t, 0x180, SUB["TimeUpCount"])
    if k is None:
        return f, "TimeUp: the countdown is not where expected"
    if not (x.u32(k + 5) == x.u32(k + 18) == x.u32(k + 31) == f["offTime"]):
        return f, "TimeUp: the countdown uses another field than the time"
    r = f["requestReturn"] = at["RequestReturn"]
    f["offState"], f["offPrev"] = x.u32(r + 15), x.u32(r + 23)
    if x.u32(r + 29) != f["offState"] or f["offPrev"] != f["offState"] + 1:
        return f, "RequestReturn: the state fields do not agree"
    f["setBehavior"] = x.rel32(r + 38, 1, 5)
    if x.first_in(f["setBehavior"], 64, SUB["SetBehaviorStart"]) != f["setBehavior"]:
        return f, "RequestReturn: the jump does not reach SetBattleBehavior"
    tk = f["tick"] = at["Tick"]
    call = x.first_in(tk, 0xC0, SUB["TickDispatch"])
    if call is None:
        return f, "Tick: the dispatcher call is not where expected"
    d = f["dispatcher"] = x.rel32(call + 14, 1, 5)
    sw = x.first_in(d, 0xC0, SUB["DispatchSwitch"])
    if sw is None:
        return f, "Tick: the dispatcher does not switch on a state"
    if x.u32(sw + 3) != f["offState"]:
        return f, "Tick: the dispatcher switches on another field"
    f["timeUpSlot"] = x.u32(sw + 54)
    for key in ("offTime", "offState", "offFrozen", "offReason"):
        if not 0x400 <= f[key] <= 0x2000:
            return f, "field offsets out of range"
    if at["AppearFinished"] is not None:
        a = f["appearFinished"] = at["AppearFinished"]
        f["offAppeared"], f["offUltBegun"] = x.u32(a + 0x20), x.u32(a + 0x27)
    return f, ""


def resolve_gauge(x):
    """The same steps as Sites::ResolveGauge. Returns (found dict, '' or why not)."""
    f, at, counts = {}, {}, {}
    for name, pat in GAUGE.items():
        at[name], counts[name] = x.unique(pat)
    f["counts"] = counts
    for n in GAUGE:
        if at[n] is None:
            return f, f"pattern {n} ({counts[n]} matches)"
    fill = f["fill"] = at["GaugeFill"]
    f["global"] = x.rel32(fill + 30, 3, 7)
    f["offRate"], f["offCount"], f["offPoints"] = x.u32(fill + 118), x.u32(fill + 127), x.u32(fill + 153)
    if x.u32(fill + 147) != f["offCount"]:
        return f, "GaugeFill: the count is stored in another field"
    full = at["GaugeFull"]
    if x.rel32(full + 4, 1, 5) != fill:
        return f, "GaugeFull: the call does not reach GaugeFill"
    if x.rel32(full + 9, 3, 7) != f["global"]:
        return f, "GaugeFull: it checks another object than GaugeFill's"
    f["offMax"] = x.u32(full + 18)
    if x.u32(full + 24) != f["offPoints"]:
        return f, "GaugeFull: it compares another field than the points"
    offs = [f["offPoints"], f["offMax"], f["offRate"], f["offCount"]]
    if any(v < 8 or v > 0x1000 or v & 3 for v in offs):
        return f, "gauge field offsets out of range"
    if len(set(offs)) != 4:
        return f, "gauge fields overlap"
    return f, ""


def resolve_bar(x):
    """The same steps as Sites::ResolveBar, then what Sites::CheckMachine checks in the running game, done on the file:
    the "appeared" state's table entry is found as the one qword holding its entry function's address."""
    f, at, counts = {}, {}, {}
    for name, pat in BAR.items():
        at[name], counts[name] = x.unique(pat)
    f["counts"] = counts
    for n in BAR:
        if at[n] is None:
            return f, f"pattern {n} ({counts[n]} matches)"
    u8 = lambda va: x.read(va, 1)[0]
    i8 = lambda va: struct.unpack("<b", x.read(va, 1))[0]
    q = lambda va: struct.unpack("<Q", x.read(va, 8))[0]
    is_at = lambda va, pat: x.first_in(va, len(pat.split()), pat) == va
    s, e, m = at["BarAppeared"], at["BarEnded"], at["BarManager"]
    f["modeOff"], mode_alt, machine_alt = u8(s + 17), u8(s + 18), x.u32(s + 31)
    f["modeBar"], f["machineBar"], f["called"] = u8(s + 40), i8(s + 46), u8(s + 51)
    is_slot, f["appeared"], set_slot = u8(s + 57), u8(s + 66), u8(s + 72)
    if not u8(s + 39) == u8(e + 15) == u8(e + 21) == f["modeOff"]:
        return f, "the handlers read different mode fields"
    if u8(e + 16) != mode_alt or u8(e + 22) != f["modeBar"] or mode_alt == f["modeBar"]:
        return f, "the handlers check different modes"
    if i8(e + 33) != f["machineBar"] or x.u32(e + 50) != machine_alt:
        return f, "the handlers use different machines"
    if u8(e + 46) != set_slot or set_slot == is_slot:
        return f, "the handlers call different virtuals"
    f["ended"] = u8(e + 38)
    if len({f["called"], f["appeared"], f["ended"]}) != 3:
        return f, "the states overlap"
    f["global"] = x.rel32(m + 18, 3, 7)
    if x.rel32(m + 42, 3, 7) != f["global"]:
        return f, "the summon manager is read from two places"
    f["inner"] = i8(m + 28)
    ae = f["appearedEntry"] = at["BarAppearedEntry"]
    show = f["show"] = x.rel32(ae + 47, 1, 5)
    if not is_at(show, SUB["BarShowShape"]):
        return f, "the show routine is not as expected"
    flag = f["shownFlag"] = x.rel32(show + 25, 3, 7)
    if x.rel32(show + 41, 2, 7) != flag:
        return f, "the show routine sets another flag than it checks"
    set_bar = f["setBar"] = x.rel32(show + 79, 1, 5)
    if not is_at(set_bar, SUB["BarSetShape"]):
        return f, "the show routine does not reach the HUD"
    # The machine's table, as CheckMachine reads it in the game.
    needle, hits = struct.pack("<Q", ae), []
    for name, sva, vs, raw, rs in x.sections:
        if name == b".text":
            continue
        k = x.data.find(needle, raw, raw + min(vs, rs))
        while k >= 0:
            if (k - raw) % 8 == 0:
                hits.append(x.base + sva + k - raw)
            k = x.data.find(needle, k + 1, raw + min(vs, rs))
    if len(hits) != 1:
        return f, f"{len(hits)} table entries for the 'appeared' state"
    entry = hits[0] - 8
    if x.u32(entry) != f["appeared"]:
        return f, "the 'appeared' table entry has another state"
    tick = q(entry + 16)
    if not is_at(tick, SUB["BarAppearedTickShape"]) or u8(tick + 25) != set_slot:
        return f, "the 'appeared' tick is not as expected"
    out = f["out"] = u8(tick + 17)
    near = lambda state: [entry + 0x20 * d for d in range(-4, 5) if x.u32(entry + 0x20 * d) == state]
    outs, endeds = near(out), near(f["ended"])
    if len(outs) != 1 or len(endeds) != 1 or not near(f["called"]):
        return f, "the table lacks a state near the 'appeared' entry"
    if x.read(q(outs[0] + 8), 3) not in (b"\xc2\x00\x00",) and x.read(q(outs[0] + 8), 1) != b"\xc3":
        return f, "the 'out' state's entry does something"
    ended_entry = q(endeds[0] + 8)
    if not is_at(ended_entry, SUB["BarEndedEntryShape"]):
        return f, "the 'ended' entry is not as expected"
    hide = f["hide"] = x.rel32(ended_entry + 17, 1, 5)
    if not (is_at(hide, SUB["BarHideShape"]) and x.rel32(hide + 25, 3, 7) == flag and x.rel32(hide + 46, 3, 7) == flag
            and x.rel32(hide + 88, 1, 5) == set_bar and x.rel32(hide + 13, 1, 5) == x.rel32(show + 13, 1, 5)):
        return f, "the 'ended' entry does not hide the bar the show routine shows"
    for shape in ("MachineSetStateShape", "MachineIsStateShape"):
        if x.unique(SUB[shape])[1] < 1:
            return f, f"{shape}: no function of that shape"
    return f, ""


def main(argv):
    expect = "--expect-steam" in argv
    paths = [a for a in argv if not a.startswith("--")]
    if not paths:
        print(__doc__)
        return 2
    bad = 0
    for i, path in enumerate(paths):
        x = Exe(path)
        f, why = resolve(x)
        print(f"== {path} ({len(x.data):,} bytes)")
        print("   matches:", ", ".join(f"{k} {v}" for k, v in f["counts"].items()))
        if why:
            print("   OFF:", why)
            bad += 1
            continue
        for k, v in f.items():
            if k != "counts":
                print(f"   {k:15} {v:#x}" + (f"  (+{v - x.base:#x})" if v > x.base else ""))
        if expect and i == 0:
            diff = {k: (f.get(k), v) for k, v in STEAM.items() if f.get(k) != v}
            print("   Steam 1.005 hand-found values:", "all agree" if not diff else f"DIFFER {diff}")
            bad += bool(diff)
        b, bwhy = resolve_bar(x)
        print("   bar matches:", ", ".join(f"{k} {v}" for k, v in b["counts"].items()))
        if bwhy:
            print("   BAR OFF:", bwhy)
            bad += 1
        else:
            for k, v in b.items():
                if k != "counts":
                    print(f"   {k:15} {v:#x}" + (f"  (+{v - x.base:#x})" if v > x.base else ""))
            if expect and i == 0:
                diff = {k: (b.get(k), v) for k, v in STEAM_BAR.items() if b.get(k) != v}
                print("   Steam 1.005 bar values:", "all agree" if not diff else f"DIFFER {diff}")
                bad += bool(diff)
        counts = {k: x.unique(v)[1] for k, v in OPTIONS.items()}
        print("   option matches:", ", ".join(f"{k} {v}" for k, v in counts.items()))
        if set(counts.values()) != {1}:
            print("   OPTIONS: a pattern does not match once")
            bad += 1
        g, gwhy = resolve_gauge(x)
        print("   gauge matches:", ", ".join(f"{k} {v}" for k, v in g["counts"].items()))
        if gwhy:
            print("   GAUGE OFF:", gwhy)
            bad += 1
            continue
        for k, v in g.items():
            if k != "counts":
                print(f"   {k:15} {v:#x}" + (f"  (+{v - x.base:#x})" if v > x.base else ""))
        if expect and i == 0:
            diff = {k: (g.get(k), v) for k, v in STEAM_GAUGE.items() if g.get(k) != v}
            print("   Steam 1.005 gauge values:", "all agree" if not diff else f"DIFFER {diff}")
            bad += bool(diff)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
