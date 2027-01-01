"""Generate C++20 basic blocks from the Neuromancer program and overlay disks."""

import sys
from pathlib import Path

data = Path(__file__).resolve().parents[1] / "data"
ds = [(data / f"neuromancer{i}.d64").read_bytes() for i in range(1, 5)]


def block(d, t, s):
    i = (sum(([21] * 17 + [19] * 7 + [18] * 6 + [17] * 5)[: t - 1]) + s) * 256
    disk = ds[d - 1]
    n = int.from_bytes(disk[i : i + 2], "little")
    # Track 18 sector 0 is the allocation map, skipped by the game loader.
    if i < 0x16500:
        disk = disk[:0x16500] + disk[0x16600:]
    return disk[i + 2 : i + 2 + n]


table = block(1, 6, 19)

# Follow the branch targets in each bank. Ignore operands when compiling
# operations: the game patches addresses, immediates and even jump targets.

valid = set(
    bytes.fromhex("""
01 05 06 08 09 0a 0d 0e 10 11 15 16 18 19 1d 1e
20 21 24 25 26 28 29 2a 2c 2d 2e 30 31 35 36 38 39 3d 3e
40 41 45 46 48 49 4a 4c 4d 4e 50 51 55 56 58 59 5d 5e
60 61 65 66 68 69 6a 6c 6d 6e 70 71 75 76 78 79 7d 7e
81 84 85 86 88 8a 8c 8d 8e 90 91 94 95 96 98 99 9a 9d
a0 a1 a2 a4 a5 a6 a8 a9 aa ac ad ae b0 b1 b4 b5 b6 b8 b9 ba bc bd be
c0 c1 c4 c5 c6 c8 c9 ca cc cd ce d0 d1 d5 d6 d8 d9 dd de
e0 e1 e4 e5 e6 e8 e9 ea ec ed ee f0 f1 f5 f6 f9 fd fe
""")
)
hooks = {0x4BEC, 0x4BEE, 0x4E84, 0x4EE6, 0x4E65, 0x621B, 0x5962, 0x5AA3, 0x5A62}
banks = [
    (0x4300, block(1, 1, 2)),
    (0xB800, block(1, 3, 10)),
    (0x8400, block(1, 32, 10)),
    (0x1000, block(1, 7, 16)),  # cyberspace programs and epilogue
    (0xE000, block(1, 33, 9)),  # ICE and AI combat
]
roots = {
    0x4300,
    0x8400,
    0x4CDE,
    0x4E65,
    0x621B,
    0x6158,
    0x85C2,
    0x16EB,
    0x187E,
    0x18DB,
    0x17D4,
    0xE03F,
    0xE68D,
    0x59EC,
    0x59D8,
    0x598E,
    0x59E1,
    0x5AA2,
}

# Public jump table used by the overlays.
roots.update(i for i in range(0x4300, 0x4480, 3) if banks[0][1][i - 0x4300] == 0x4C)


def translate(base, data, entries, external):
    pending = set(entries)
    leaders = set(entries)
    ops = {}
    while pending:
        addr = pending.pop()
        while addr not in ops:
            i = addr - base
            if not 0 <= i < len(data):
                external.add(addr)
                break
            op = data[i]
            if op not in valid or addr in hooks - {0x4E65, 0x621B}:
                break
            branch = op & 31 == 16
            size = (
                1
                if op in (0x40, 0x60) or op & 15 in (8, 10)
                else 3
                if op == 32 or op & 15 in (12, 13, 14) or op & 31 == 25
                else 2
            )
            if i + size > len(data):
                break
            ops[addr] = (op, size)
            if branch or op in (32, 76):
                dest = (
                    addr
                    + 2
                    + int.from_bytes(data[i + 1 : i + 2], "little", signed=True)
                    if branch
                    else int.from_bytes(data[i + 1 : i + 3], "little")
                )
                leaders.add(dest)
                pending.add(dest)
            addr += size
            if op in (32, 64, 76, 96, 108) or branch:
                leaders.add(addr)
            if op in (64, 76, 96, 108):
                break
    leaders.update(hooks | {0x545C, 0x17D4, 0x18DB, 0x1940, 0x1BE8, 0x1C92, 0xE26F})
    result = []
    used = set()
    for start in sorted(ops):
        if start in used:
            continue
        addr = start
        codes = []
        while addr in ops and len(codes) < 12:
            op, size = ops[addr]
            codes.append(hex(op))
            used.add(addr)
            addr += size
            if addr in leaders:
                break
        # The column blitter patches LDA #fill to LDA (source),Y.
        if start == 0x54BA:
            result.append(
                f"case 0x54ba: if(m[pc]==0xb1) return run<0xb1,{','.join(codes[1:])}>(budget);"
            )
            result.append(f"return run<{','.join(codes)}>(budget);")
            continue
        result.append(f"case {hex(start)}: return run<{','.join(codes)}>(budget);")
    return "\n".join(result)


def emit():
    groups = []
    roots.update(range(0x1000, 0x1027, 3))
    for base, selector, variants, entries in [
        (
            0xF000,
            "room",
            [
                (i, block(table[120 + i] & 15, table[i], table[60 + i])[:3072])
                for i in range(58)
                if table[i] != 255
            ],
            [10, 13, 16],
        ),
        (
            0x7400,
            "m[0x7403]",
            list(
                enumerate(
                    block(*args)
                    for args in [(1, 12, 3), (1, 7, 0), (4, 1, 0), (2, 1, 9), (2, 1, 0)]
                )
            ),
            [0, 4, 7, 10, 13],
        ),
        (
            0xA00,
            "m[0xa03]",
            list(enumerate(block(2, *args) for args in [(4, 10), (4, 16), (5, 1)])),
            [0, 8],
        ),
    ]:
        cases = []
        for ident, data in variants:
            code = translate(
                base, data, [base + i for i in entries if data[i] == 76], roots
            )
            cases.append(f"case {ident}: switch(pc){{{code}}} return 0;")
        groups.append(
            f"if(pc>={hex(base)} && pc<{hex(base + (1536 if base == 0xA00 else 4096))}){{switch({selector}){{"
            + "\n".join(cases)
            + "} return 0;}"
        )
    while True:
        before = len(roots)
        core = [translate(base, data, roots.copy(), roots) for base, data in banks]
        if len(roots) == before:
            break
    return "\n".join(groups) + "\nswitch(pc){\n" + "\n".join(core) + "\n} return 0;\n"


Path(sys.argv[1]).write_text(emit())
