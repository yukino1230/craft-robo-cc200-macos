#!/usr/bin/env python3
"""Craft ROBO CC200-20 をデフォルメしたアイコンを描く。

  python3 tools/make_icon.py icons/icon.png     # 512px の PNG(確かめる用)
  python3 tools/make_icon.py --all icons        # 48/128/512 の PNG を作る

実機の特徴を残してある:
  - 横に長く背の低い、角の丸い筐体
  - 左右がクリーム色のキャップ、間が白っぽいパネル
  - 右のキャップに丸い電源ボタン
  - 前面に突き出した濃いグレーのリブ付きトレイ
  - そこから材料が出てきて、切り抜かれた形が乗っている

実機のカバーに貼ってある切り文字は持ち主のものなので入れない。

PNG は PAPPL のプリンタアプリが printer-icons として配る。Pillow が要る。
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFilter

N  = 1024
SS = 3                      # 3倍で描いて縮める(輪郭を滑らかにする)

CAP       = (226, 216, 190)   # 左右のキャップ(日に焼けたクリーム)
CAP_DARK  = (203, 192, 165)
PANEL     = (240, 238, 232)   # 中央のパネル(白っぽい)
PANEL_HI  = (250, 249, 246)
EDGE      = (168, 160, 144)   # 輪郭(白背景で沈まないように)
TRAY      = (128, 130, 132)   # 前面のトレイ
TRAY_DARK = (104, 106, 109)
RIB       = (112, 114, 117)
BTN       = (74, 128, 196)    # 電源ボタン
BTN_DARK  = (52, 96, 156)
SHEET     = (252, 252, 250)   # 材料
SHEET_ED  = (176, 176, 170)
VINYL     = (32, 64, 196)     # 切り抜いた形(実機で使っている青い塩ビ)
VINYL_ED  = (18, 40, 142)
SHADOW    = (0, 0, 0, 60)


def star(cx, cy, r, inner=0.46, n=5, rot=-90):
    import math
    pts = []
    for i in range(n * 2):
        a = math.radians(rot + i * 180 / n)
        rr = r if i % 2 == 0 else r * inner
        pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
    return pts


def draw_icon():
    big = N * SS
    img = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    def S(*v): return [round(x * SS) for x in v]
    def P(pts): return [round(x * SS) for p in pts for x in p]

    # 影(本体の下)
    sh = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    ImageDraw.Draw(sh).ellipse(S(110, 600, 914, 712), fill=SHADOW)
    img.alpha_composite(sh.filter(ImageFilter.GaussianBlur(14 * SS)))

    # 前面のトレイ(リブ付き)。本体より一段手前・下
    d.rounded_rectangle(S(104, 560, 920, 650), radius=22 * SS, fill=TRAY, outline=EDGE, width=3 * SS)
    d.rounded_rectangle(S(104, 614, 920, 650), radius=22 * SS, fill=TRAY_DARK)
    for x in range(150, 880, 46):
        d.rounded_rectangle(S(x, 578, x + 7, 606), radius=4 * SS, fill=RIB)

    # ローラーつまみ。左の側面に付いているので、正面からは端から覗くだけ。
    # 本体より先に描いて、残りは本体に隠れさせる
    d.rounded_rectangle(S(44, 452, 150, 524), radius=20 * SS, fill=CAP_DARK, outline=EDGE, width=3 * SS)
    for y in range(464, 520, 13):
        d.line([*S(54, y), *S(76, y)], fill=EDGE, width=2 * SS)

    # 本体(横に長い、角の丸い箱)
    d.rounded_rectangle(S(80, 286, 944, 578), radius=58 * SS, fill=CAP, outline=EDGE, width=3 * SS)
    d.rounded_rectangle(S(80, 508, 944, 578), radius=58 * SS, fill=CAP_DARK)
    d.rectangle(S(80, 508, 944, 540), fill=CAP_DARK)

    # 中央のパネル(左右のキャップを残して一段明るい)
    d.rounded_rectangle(S(214, 304, 810, 520), radius=30 * SS, fill=PANEL, outline=EDGE, width=2 * SS)
    d.rounded_rectangle(S(214, 304, 810, 372), radius=30 * SS, fill=PANEL_HI)
    d.rectangle(S(214, 348, 810, 372), fill=PANEL_HI)

    # 右のキャップの電源ボタン。実機は右の下寄りに付いている
    d.ellipse(S(846, 462, 906, 522), fill=BTN_DARK)
    d.ellipse(S(851, 467, 901, 517), fill=BTN)
    d.arc(S(863, 479, 889, 505), start=300, end=240, fill=PANEL_HI, width=5 * SS)
    d.line([*S(876, 474), *S(876, 491)], fill=PANEL_HI, width=5 * SS)

    # 材料(トレイの上に出てくる)。手前ほど広がる
    sheet = [(312, 596), (712, 596), (770, 908), (254, 908)]
    d.polygon(P(sheet), fill=SHEET)
    d.line(P(sheet[:2]), fill=SHEET_ED, width=3 * SS)
    d.line(P([sheet[1], sheet[2]]), fill=SHEET_ED, width=3 * SS)
    d.line(P([sheet[2], sheet[3]]), fill=SHEET_ED, width=3 * SS)
    d.line(P([sheet[3], sheet[0]]), fill=SHEET_ED, width=3 * SS)

    # 切り抜いた形(星)。小さい表示で潰れないように、濃い青で縁を取る
    pts = star(512, 760, 136)
    d.polygon(P(pts), fill=VINYL, outline=VINYL_ED, width=4 * SS)

    return img.resize((N, N), Image.LANCZOS)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    allout = "--all" in sys.argv
    img = draw_icon()
    if not allout:
        out = args[0] if args else "icon.png"
        os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
        img.resize((512, 512), Image.LANCZOS).save(out, optimize=True)
        print("できました:", out)
        return

    outdir = args[0] if args else "icons"
    os.makedirs(outdir, exist_ok=True)
    for size in (48, 128, 512):
        p = os.path.join(outdir, f"icon-{size}.png")
        img.resize((size, size), Image.LANCZOS).save(p, optimize=True)
        print("できました:", p)


if __name__ == "__main__":
    main()
