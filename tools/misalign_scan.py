#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""(v1.4.2) the build's gate on misaligned word accesses (the FM-1 faults on one: MA-01, v1.4's dc_hash at 2 mod 4).

A may-analysis over the image's disassembly (pi32v2 objdump -d): per function a control flow (fall-through, goto edges,
the predicated blocks), each register a set of possible constants (at most CAP, else unknown), a constant that names a
symbol (`<name : addr>`) tagged as an address. Every 16- or 32-bit access (h[..], [..], d[..], the multiple loads and
stores {..} = [..]) whose base may hold such an address (+ its offset, or + a known index) is checked against its width:
one off its alignment in RAM (0x1C00000 .. 0x1D00000), the image (0x2000000 .. 0x2200000) or the flash's data
(0xC8000 .. 0xE0000) is a finding. Accesses through a base it cannot know (a pointer argument, a loaded pointer) are not
judged: the link's own alignment check (build.py check: PUNNED, NARROW_OK) covers the objects.

tools/build.py check() runs it on every build and fails on any finding. By hand:
    python3 tools/misalign_scan.py build/felucca.dis SYMS   (SYMS: objdump -t build/felucca.elf)
(ported from the v1.4.2 audit's misalign2.py: the same analysis, on text instead of files)"""
import bisect
import re
import sys

LINE = re.compile(r"^\s+([0-9a-f]+):\s+(?:[0-9a-f]{2} )+\s*\t(.*)$")
FUNC = re.compile(r"^([A-Za-z_][\w.]*):$")
CAP = 16

TAG = 1 << 40
def isaddr(v):
    if not v & TAG:
        return False
    v &= 0xFFFFFFFF
    return 0x1C00000 <= v < 0x1D00000 or 0x2000000 <= v < 0x2200000 or 0xC8000 <= v < 0xE0000

def load_syms(text):
    syms = []
    for ln in text.splitlines():
        m = re.match(r"^([0-9a-f]{8}) .{7} (\S+)\s+([0-9a-f]{8}) (\S+)$", ln)
        if m and int(m[3], 16):
            syms.append((int(m[1], 16), int(m[3], 16), m[4], m[2]))
    syms.sort()
    return syms

def scan(dis, symt):
    """dis: objdump -d of the image; symt: its objdump -t. The findings: "function address: what", sorted"""
    syms = load_syms(symt)
    keys = [s[0] for s in syms]
    def symname(a):
        i = bisect.bisect_right(keys, a) - 1
        while i >= 0 and syms[i][0] + syms[i][1] <= a and syms[i][0] > a - 0x10000:
            i -= 1
        if i >= 0 and syms[i][0] <= a < syms[i][0] + syms[i][1]:
            return f"{syms[i][2]}+{a - syms[i][0]:#x} [{syms[i][3]} obj@{syms[i][0]:#x}]"
        return f"{a:#x}"
    funcs, cur = [], None
    for ln in dis.splitlines():
        m = FUNC.match(ln)
        if m:
            cur = [m[1], []]
            funcs.append(cur)
            continue
        if cur is None:
            continue
        m = LINE.match(ln)
        mt = re.match(r"^\s+([0-9a-f]+):\s+(?:[0-9a-f]{2} )+\s*< (\d+) : 0x[0-9A-F]+ >$", ln)
        if mt:
            cur[1].append((int(mt[1], 16), "TBL " + mt[2]))
        elif m:
            cur[1].append((int(m[1], 16), m[2]))
        elif re.match(r"^\s+\} else \{\s*$", ln):
            cur[1].append((None, "ELSE"))
        elif re.match(r"^\s+\}(\s+<[^>]*>)?\s*$", ln):
            cur[1].append((None, "}"))
    findings = set()
    for name, ins in funcs:
        idx = {a: i for i, (a, t) in enumerate(ins) if a is not None}
        clean = []
        for a, t in ins:
            txt = re.sub(r"<[^>]*>", "", re.sub(r"\s+#.*$", "", t)).strip()
            clean.append(txt)
        n = len(ins)
        IN = [None] * (n + 1)
        IN[0] = {}
        work = [0]
        def join(i, s):
            if i >= n:
                return
            if IN[i] is None:
                IN[i] = dict(s)
                work.append(i)
                return
            old = IN[i]
            new = {}
            for r in set(old) & set(s):
                if old[r] is None or s[r] is None:
                    new[r] = None
                else:
                    u = old[r] | s[r]
                    new[r] = u if len(u) <= CAP else None
            # regs missing in one side: unknown
            if new != old:
                IN[i] = new
                work.append(i)
        def val(s, r):
            return s.get(r)
        iters = 0
        stack_blocks = []
        while work and iters < 200000:
            iters += 1
            i = work.pop()
            # walk straight-line from i, handling predicated blocks inline
            s = dict(IN[i])
            j = i
            saved = []
            while j < n:
                a, t = ins[j]
                txt = clean[j]
                if a is None and t == "ELSE":
                    if saved:
                        pre = saved.pop()
                        saved.append(("ELSE", dict(s)))
                        s = dict(pre)
                    j += 1
                    continue
                if a is None:          # end of predicated block: union with state before it
                    if saved:
                        pre = saved.pop()
                        if isinstance(pre, tuple):
                            pre = pre[1]
                        merged = {}
                        for r in set(pre) & set(s):
                            if pre[r] is None or s[r] is None:
                                merged[r] = None
                            else:
                                u = pre[r] | s[r]
                                merged[r] = u if len(u) <= CAP else None
                        s = merged
                    j += 1
                    continue
                if j != i and IN[j] is not None and not saved:
                    join(j, s)
                    break
                if t.startswith("TBL "):
                    break
                if re.match(r"^tb[bh] \[r\d+\]$", txt):
                    k = j + 1
                    base = None
                    while k < n and ins[k][0] is not None and ins[k][1].startswith("TBL "):
                        if base is None:
                            base = ins[k][0]
                        tgt = base + 2 * int(ins[k][1].split()[1])
                        if tgt in idx:
                            join(idx[tgt], s)
                        k += 1
                    break
                # access checks
                def chk(width, base, offs, kind):
                    vs = val(s, base)
                    if not vs:
                        return
                    for v in vs:
                        if not isaddr(v):
                            continue
                        for o in offs:
                            ea = ((v & 0xFFFFFFFF) + o) & 0xFFFFFFFF
                            if ea % width:
                                findings.add((name, a, f"{kind}{width*8}-bit at {symname(ea)} :: {t.strip()}  || {base} may be " + ", ".join(symname(x & 0xFFFFFFFF) if isaddr(x) else hex(x & 0xFFFFFFFF) for x in sorted(vs))))
                for mm in re.finditer(r"(\b[bhd])?\[(\+\+)?(r\d+)(\+\+)?(?:([+=])(-?\d+|r\d+(?:<<\d+)?))?\]", txt):
                    pre, preinc, base, postinc, op, arg = mm.groups()
                    width = {None: 4, "b": 1, "h": 2, "d": 4}[pre]
                    if width == 1:
                        continue
                    if arg and arg.startswith("r"):
                        sh = int(arg.split("<<")[1]) if "<<" in arg else 0
                        ir = arg.split("<<")[0]
                        iv = val(s, ir)
                        if iv:
                            chk(width, base, [(x & 0xFFFFFFFF) << sh for x in iv], "idx ")
                        elif (1 << sh) % width == 0:
                            chk(width, base, [0], "idx? ")
                        continue
                    off = int(arg) if arg else 0
                    chk(width, base, [0] if postinc else [off], "")
                mm = re.search(r"\{[^}]*\}\s*=\s*\[(r\d+)\+?\]|\[(r\d+)\+?\]\s*=\s*\{", txt)
                if mm:
                    chk(4, mm[1] or mm[2], [0], "multi ")
                # control flow
                gm = re.search(r"goto -?\d+ <[^:>]*: ([0-9a-f]+) >", t)
                is_cond = txt.startswith("if") or txt.startswith("ifs")
                # register updates
                if re.search(r"\bcall\b", txt):
                    for r in ("r0", "r1", "r2", "r3"):
                        s[r] = None
                else:
                    for mm in re.finditer(r"\[(\+\+)?(r\d+)(\+\+)?=(-?\d+)\]", txt):
                        r = mm[2]
                        if s.get(r):
                            s[r] = {((x & 0xFFFFFFFF) + int(mm[4])) & 0xFFFFFFFF | (x & TAG) for x in s[r]}
                    mm = re.search(r"\[(r\d+)\+\]", txt)
                    if mm:
                        s[mm[1]] = None
                    mw2 = re.match(r"^(r\d+)_(r\d+)\s*=|^\{([^}]*)\}\s*=", txt)
                    m1 = re.match(r"^(r\d+) = (-?\d+)$", txt)
                    m2 = re.match(r"^(r\d+) = (r\d+)$", txt)
                    m3 = re.match(r"^(r\d+) = (r\d+) \+ (-?\d+)$", txt)
                    m4 = re.match(r"^(r\d+) \+= (-?\d+)$", txt)
                    m5 = re.match(r"^(r\d+) = (r\d+) \+ (r\d+)$", txt)
                    m6 = re.match(r"^(r\d+) \+= (r\d+)$", txt)
                    m7 = re.match(r"^(r\d+) = (r\d+) << (\d+)$", txt)
                    mw = re.match(r"^(r\d+)\s*(?:=|\+=|-=|\*=|&=|\|=|\^=|<<=|>>=|>>>=)", txt)
                    def binop(x, y, f, keep=True):
                        if not x or not y:
                            return None
                        u = {(f(p & 0xFFFFFFFF, q & 0xFFFFFFFF) & 0xFFFFFFFF) | (((p | q) & TAG) if keep else 0) for p in x for q in y}
                        return u if len(u) <= CAP else None
                    if mw2:
                        regs = [mw2[1], mw2[2]] if mw2[1] else re.findall(r"r\d+", mw2[3])
                        for r in regs:
                            s[r] = None
                    elif m1:
                        tg = TAG if re.search(r"<(?!build/)[^>:]+:", t) else 0
                        s[m1[1]] = {(int(m1[2]) & 0xFFFFFFFF) | tg}
                    elif m2:
                        s[m2[1]] = val(s, m2[2])
                    elif m3:
                        s[m3[1]] = binop(val(s, m3[2]), {int(m3[3])}, lambda p, q: p + q)
                    elif m4:
                        s[m4[1]] = binop(val(s, m4[1]), {int(m4[2])}, lambda p, q: p + q)
                    elif m5:
                        s[m5[1]] = binop(val(s, m5[2]), val(s, m5[3]), lambda p, q: p + q)
                    elif m6:
                        s[m6[1]] = binop(val(s, m6[1]), val(s, m6[2]), lambda p, q: p + q)
                    elif m7:
                        s[m7[1]] = binop(val(s, m7[2]), {int(m7[3])}, lambda p, q: p << q, False)
                    elif mw:
                        s[mw[1]] = None
                if txt.endswith("{"):
                    saved.append(dict(s))
                    j += 1
                    continue
                if gm:
                    tgt = int(gm[1], 16)
                    if tgt in idx:
                        join(idx[tgt], s)
                    if not is_cond and not saved:
                        break
                if txt == "rts" or re.match(r"^\{pc", txt) or (txt.startswith("goto") and not gm):
                    if not saved:
                        break
                j += 1
                if j < n and IN[j] is not None and not saved:
                    join(j, s)
                    break
    return [f"{f} {a:#x}: {msg}" for f, a, msg in sorted(findings, key=lambda x: (x[1], x[0], x[2]))]


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    with open(argv[1], errors="replace") as f:
        dis = f.read()
    with open(argv[2], errors="replace") as f:
        symt = f.read()
    found = scan(dis, symt)
    for ln in found:
        print(ln)
    print(f"# {len(found)} findings", file=sys.stderr)
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
