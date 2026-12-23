#!/usr/bin/env python3
"""prof_report.py PROF.BIN ELF [LOG] [--top N] [--time A-B] [--under NAME] [--callers NAME]

Function tables per thread from the Switch's sampling profiler (profile=on in settings.ini, switch/profiler.cpp).

  PROF.BIN       logs/prof.bin of the run
  ELF            build-switch/frwl.elf of the build that ran: the samples are its addresses
  LOG            logs/frwl_NNN.log of the same run: names the threads
  --top N        rows a table (25)
  --time A-B     only the samples from A to B seconds after the start
  --under NAME   only the samples with a function whose name holds NAME on the stack, shares of those
  --callers NAME who calls the functions whose name holds NAME

Tables, as shares of the thread's samples:
  self       the function the thread was in
  inclusive  the functions on the stack, itself included (up to 15 deep)
  pairs      the function it was in, and its caller

nm comes from devkitA64, or from the frwl-nx Docker image without it. python3 tools/prof_report.py --selftest checks the reading.
"""
import argparse
import bisect
import collections
import os
import re
import struct
import subprocess
import sys

RECORD = struct.Struct("<HHII13I")
NOWHERE = 0xFFFFFFFF
NM = "/opt/devkitpro/devkitA64/bin/aarch64-none-elf-nm"


def symbols(nm_out):
    addrs, names = [], []
    for line in nm_out.splitlines():
        parts = line.split(None, 2)
        if len(parts) == 3 and parts[1] in "tTwW" and not parts[2].startswith("$"):
            addrs.append(int(parts[0], 16))
            names.append(re.sub(r"\(anonymous namespace\)::", "", parts[2]).split("(")[0])
    return addrs, names


def run_nm(elf):
    elf = os.path.abspath(elf)
    cmd = [NM, "-nC", elf]
    if not os.access(NM, os.X_OK):
        folder = os.path.dirname(elf)
        cmd = ["docker", "run", "--rm", "-v", f"{folder}:{folder}:ro", "frwl-nx"] + cmd
    return subprocess.run(cmd, capture_output=True, text=True, check=True).stdout


def name_of(syms, a):
    if a == NOWHERE:
        return "(outside: kernel)"
    i = bisect.bisect_right(syms[0], a) - 1
    return syms[1][i] if i >= 0 else "?"


def stack(syms, pc, lr, ret):
    """The sample's functions, innermost first. lr is the caller while the function has no frame of its own, else it
    points back into the function, or to the caller the chain gives too."""
    chain = [name_of(syms, pc)]
    rest = [name_of(syms, r) for r in ret if r != NOWHERE]
    if lr != NOWHERE:
        caller = name_of(syms, lr)
        if caller != chain[0] and (not rest or caller != rest[0]):
            chain.append(caller)
    return chain + rest


def read(data, syms, window=None):
    """{slot: [stack, ...]}"""
    per, wraps, last = collections.defaultdict(list), 0, 0
    for slot, when, pc, lr, *ret in RECORD.iter_unpack(data[: len(data) // RECORD.size * RECORD.size]):
        if when + 30000 < last:
            wraps += 1
        last = when
        at = (when + wraps * 65536) / 100.0
        if window and not window[0] <= at <= window[1]:
            continue
        per[slot].append(stack(syms, pc, lr, ret))
    return per


def table(title, counter, n, top, out):
    print(f"-- {title} --", file=out)
    for key, k in counter.most_common(top):
        print(f"  {100.0 * k / n:5.1f}%  {key}", file=out)


def report(per, names, top, under=None, callers=None, out=sys.stdout):
    for slot, stacks in sorted(per.items(), key=lambda kv: -len(kv[1])):
        total = len(stacks)
        if under:
            stacks = [s for s in stacks if any(under in f for f in s)]
        n = len(stacks)
        if not n:
            continue
        part = f", {100.0 * n / total:.1f}% of them under {under}" if under else ""
        print(f"\n=== slot {slot} ({names.get(slot, '?')}): {total} samples{part} ===", file=out)
        if callers:
            who = collections.Counter()
            for s in stacks:
                for i, f in enumerate(s):
                    if callers in f and (i + 1 == len(s) or callers not in s[i + 1]):
                        who[f"{f}  from  {s[i + 1] if i + 1 < len(s) else '?'}"] += 1
                        break
            table(f"callers of {callers}", who, n, top, out)
            continue
        table("self", collections.Counter(s[0] for s in stacks), n, top, out)
        table("inclusive", collections.Counter(f for s in stacks for f in set(s)), n, top, out)
        table("pairs", collections.Counter(f"{s[0]}  from  {s[1] if len(s) > 1 else '?'}" for s in stacks), n, top, out)


def selftest():
    import io
    syms = symbols("0000000000000000 T _start\n0000000000000100 T draw(int)\n"
                   "0000000000000200 t (anonymous namespace)::submit()\n0000000000000300 T memcpy\n")
    none = [NOWHERE] * 13

    def rec(slot, when, pc, lr, *ret):
        return RECORD.pack(slot, when, pc, lr, *(list(ret) + none)[:13])

    # a leaf with its caller in lr, a function with a stale lr into itself, and one after the clock wrapped
    data = rec(1, 65000, 0x310, 0x210, 0x110) + rec(1, 65001, 0x210, 0x220, 0x110) + rec(1, 5, 0x104, NOWHERE)
    per = read(data, syms)
    assert per[1] == [["memcpy", "submit", "draw"], ["submit", "draw"], ["draw"]], per
    assert len(read(data, syms, (655, 656))[1]) == 1
    out = io.StringIO()
    report(per, {1: "render"}, 5, out=out)
    text = out.getvalue()
    assert "slot 1 (render): 3 samples" in text and "100.0%  draw" in text and "33.3%  memcpy  from  submit" in text, text
    out = io.StringIO()
    report(per, {}, 5, callers="submit", out=out)
    assert "66.7%  submit  from  draw" in out.getvalue(), out.getvalue()
    print("selftest ok")


def main():
    if "--selftest" in sys.argv:
        return selftest()
    p = argparse.ArgumentParser(usage=__doc__)
    p.add_argument("prof")
    p.add_argument("elf")
    p.add_argument("log", nargs="?")
    p.add_argument("--top", type=int, default=25)
    p.add_argument("--time")
    p.add_argument("--under")
    p.add_argument("--callers")
    a = p.parse_args()
    names = {}
    if a.log:
        for line in open(a.log, errors="replace"):
            if m := re.search(r"profiler: slot (\d+) is (.+)", line):
                names[int(m.group(1))] = m.group(2).strip()
    window = tuple(map(float, a.time.split("-"))) if a.time else None
    with open(a.prof, "rb") as f:
        per = read(f.read(), symbols(run_nm(a.elf)), window)
    report(per, names, a.top, a.under, a.callers)


if __name__ == "__main__":
    main()
