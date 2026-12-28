#!/usr/bin/env python3
"""TTF の文字を輪郭(SVG のパス)にする。craftrobo はフォントを扱わないので、その前段。

  ttf2svg.py "/System/Library/Fonts/Supplemental/Arial Black.ttf" caciocavallo 170 out.svg
  ttf2svg.py --selftest

幅(mm)を指定すると、文字列全体がその幅になるように拡大縮小する。高さは成り行き。
単純グリフ専用で、複合グリフ(アクセント付きなど)は扱わない。カーニング表も使わない。
"""
import struct, sys


def tables(b):
    n = struct.unpack(">H", b[4:6])[0]
    t = {}
    for i in range(n):
        tag, _, off, ln = struct.unpack(">4sIII", b[12 + 16 * i:28 + 16 * i])
        t[tag.decode()] = (off, ln)
    return t


def cmap_map(b, off):
    n = struct.unpack(">H", b[off + 2:off + 4])[0]
    sub = None
    for i in range(n):
        pid, eid, o = struct.unpack(">HHI", b[off + 4 + 8 * i:off + 12 + 8 * i])
        if (pid, eid) in ((3, 1), (3, 10), (0, 3), (0, 4)): sub = off + o
    if sub is None: sys.exit("format4 の cmap が見つかりません")
    fmt, _, _, segx2 = struct.unpack(">HHHH", b[sub:sub + 8])
    if fmt != 4: sys.exit(f"cmap format {fmt} は未対応")
    seg = segx2 // 2
    rd = lambda o, k: struct.unpack(f">{k}H", b[o:o + 2 * k])
    end = rd(sub + 14, seg); start = rd(sub + 16 + segx2, seg)
    delta = rd(sub + 16 + 2 * segx2, seg); ro_off = sub + 16 + 3 * segx2
    ro = rd(ro_off, seg)
    m = {}
    for i in range(seg):
        for c in range(start[i], min(end[i], 0xFFFF) + 1):
            if ro[i] == 0:
                g = (c + delta[i]) & 0xFFFF
            else:
                p = ro_off + 2 * i + ro[i] + 2 * (c - start[i])
                g = struct.unpack(">H", b[p:p + 2])[0]
                if g: g = (g + delta[i]) & 0xFFFF
            if g: m[c] = g
    return m


def contours(b, glyf, loca, g):
    """グリフ g の輪郭を [(点, on曲線か), ...] のリストで返す"""
    if loca[g] == loca[g + 1]: return []
    o = glyf + loca[g]
    nc = struct.unpack(">h", b[o:o + 2])[0]
    if nc < 0: sys.exit("複合グリフは未対応")
    o += 10
    ends = struct.unpack(f">{nc}H", b[o:o + 2 * nc]); o += 2 * nc
    o += 2 + struct.unpack(">H", b[o:o + 2])[0]          # 命令は読み飛ばす
    npt = ends[-1] + 1
    flags = []
    while len(flags) < npt:
        f = b[o]; o += 1; flags.append(f)
        if f & 8:
            r = b[o]; o += 1; flags += [f] * r
    def coords(short_bit, same_bit):
        vals, v = [], 0
        nonlocal o
        for f in flags:
            if f & short_bit:
                d = b[o]; o += 1
                v += d if f & same_bit else -d
            elif not f & same_bit:
                v += struct.unpack(">h", b[o:o + 2])[0]; o += 2
            vals.append(v)
        return vals
    xs = coords(2, 16); ys = coords(4, 32)
    out, s = [], 0
    for e in ends:
        out.append([((xs[i], ys[i]), bool(flags[i] & 1)) for i in range(s, e + 1)])
        s = e + 1
    return out


def to_path(cs, sx, sy, ox, oy):
    """2次ベジエ。off曲線が続くときは中点が on 曲線点になる(TrueType の決まり)"""
    P = lambda p: f"{ox + p[0] * sx:.3f},{oy + p[1] * sy:.3f}"
    mid = lambda a, c: ((a[0] + c[0]) / 2, (a[1] + c[1]) / 2)
    d = []
    for pts in cs:
        if not pts: continue
        if not pts[0][1]:                      # 始点が off なら on 点まで回す
            k = next((i for i, (_, on) in enumerate(pts) if on), None)
            pts = pts[k:] + pts[:k] if k is not None else \
                  [(mid(pts[-1][0], pts[0][0]), True)] + pts
        d.append("M" + P(pts[0][0]))
        i, n = 1, len(pts)
        while i <= n:
            p, on = pts[i % n]
            if on:
                d.append("L" + P(p)); i += 1
            else:
                nx, non = pts[(i + 1) % n]
                end = nx if non else mid(p, nx)
                d.append(f"Q{P(p)} {P(end)}")
                i += 2 if non else 1
        d.append("Z")
    return "".join(d)


def convert(font, text, width_mm):
    """(SVG文字列, 幅mm, 高さmm) を返す"""
    b = open(font, "rb").read(); t = tables(b)
    ilf = struct.unpack(">h", b[t["head"][0] + 50:t["head"][0] + 52])[0]
    ng = struct.unpack(">H", b[t["maxp"][0] + 4:t["maxp"][0] + 6])[0]
    lo = t["loca"][0]
    loca = [v * 2 for v in struct.unpack(f">{ng+1}H", b[lo:lo + 2 * (ng + 1)])] if ilf == 0 \
           else list(struct.unpack(f">{ng+1}I", b[lo:lo + 4 * (ng + 1)]))
    nhm = struct.unpack(">H", b[t["hhea"][0] + 34:t["hhea"][0] + 36])[0]
    hm = t["hmtx"][0]
    adv = lambda g: struct.unpack(">H", b[hm + 4 * min(g, nhm - 1):hm + 4 * min(g, nhm - 1) + 2])[0]
    cm = cmap_map(b, t["cmap"][0])
    cont = lambda g: contours(b, t["glyf"][0], loca, g)

    glyphs, x = [], 0
    for ch in text:
        g = cm.get(ord(ch))
        if g is None: sys.exit(f"{ch!r} がフォントにありません")
        glyphs.append((g, x)); x += adv(g)
    pts = [(p[0] + gx, p[1]) for g, gx in glyphs for c in cont(g) for p, _ in c]
    if not pts: sys.exit("輪郭がありません")
    x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts)
    y0, y1 = min(p[1] for p in pts), max(p[1] for p in pts)
    s = width_mm / (x1 - x0)
    h = (y1 - y0) * s
    d = [to_path(cont(g), s, -s, (gx - x0) * s, y1 * s) for g, gx in glyphs]
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{width_mm:.2f}mm" height="{h:.2f}mm" '
           f'viewBox="0 0 {width_mm:.2f} {h:.2f}">'
           + "".join(f'<path d="{p}" fill="none" stroke="#000" stroke-width="0.3"/>' for p in d)
           + "</svg>")
    return svg, width_mm, h


FONT = "/System/Library/Fonts/Supplemental/Arial Black.ttf"


def selftest():
    import os, re
    if not os.path.exists(FONT): sys.exit(f"確認用のフォントがありません: {FONT}")
    svg, w, h = convert(FONT, "o", 10.0)
    ds = re.findall(r'd="([^"]*)"', svg)
    assert len(ds) == 1, ds
    assert ds[0].count("M") == 2 and ds[0].count("Z") == 2, "o は外周と中穴の2本のはず"
    xs = [float(v) for v in re.findall(r"[ML Q,]([\d.]+),", ds[0])]
    assert abs(min(xs)) < 0.01 and abs(max(xs) - 10.0) < 0.01, (min(xs), max(xs))
    assert 9.0 < h < 11.0, h                     # o はほぼ正方形
    svg2, _, h2 = convert(FONT, "o", 20.0)       # 幅を倍にしたら高さも倍
    assert abs(h2 - 2 * h) < 0.01, (h, h2)
    print("自己確認: OK")


if __name__ == "__main__":
    if "--selftest" in sys.argv: selftest(); sys.exit()
    if len(sys.argv) != 5: sys.exit(__doc__)
    svg, w, h = convert(sys.argv[1], sys.argv[2], float(sys.argv[3]))
    open(sys.argv[4], "w").write(svg)
    print(f"{sys.argv[4]}: {w:.1f} x {h:.1f} mm, {len(sys.argv[2])}字")
