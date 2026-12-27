# Craft ROBO を macOS から使う

グラフテックのカッティングマシン **Craft ROBO CC200-20** に、macOS から SVG を送って
描く・切るためのツールです。SVG を GP-GL（この機械のプリンタ言語）に変換して送ります。

> Send SVG to a Graphtec Craft ROBO CC200-20 from macOS. Converts SVG to GP-GL and sends it
> through the stock CUPS USB backend. No dependencies.

**入れるものはありません。** Python 3（macOS に最初から入っています）だけで動き、送信は
macOS 標準の CUPS USB バックエンドに任せています。libusb も Inkscape も要りません。

```bash
./craftrobo cut.svg              # 変換して送る
./craftrobo -o out.gpgl cut.svg  # 変換だけ
./craftrobo --selftest           # 自己確認
```

## 実機で確かめたこと（2026-12-27、CC200-20・ファーム V5.00）

ペンホルダーにボールペンを挿して紙に描かせ、スキャンして実測しました。

| | 設計 | 実測 |
|---|---|---|
| 長方形 | 60 × 40mm | 60.2 × 40.7mm |
| 70mm 離れた図形の間隔 | 70.0mm | 70.1mm |
| 円の直径 | 20.0mm | 19.8mm |
| 角丸の半径 | 2 / 5 / 10 / 14mm | 2.6 / 4.7 / 9.8 / 13.5mm |

半径がそろって 0.3〜0.5mm 小さいのは測り方の癖です（角から「いちばん近いインク」までを
測るので、線の太さの半分だけ内側に出ます）。

実測で決めた値は次の2つです。

- **1単位 = 0.05mm**（20単位/mm）
- **GP-GL の X = 紙送り方向（SVG の y）、Y = キャリッジ方向（SVG の x）**

## まだ確かめていないこと

- **切断**。刃圧（`FX`）とカッターオフセット（`FC`）は材料がないと測れないので、
  **一度も切っていません**。`--force` は送れますが未検証で、`FC` は実装していません
- 楕円（`rx≠ry`）と回転付きの円弧
- CC200-20 以外の機種

## 分かったこと

- **この機械は USB プリンタクラス**（class 7 / protocol 2）です。ベンダー固有だと思って
  libusb を用意しましたが、要りませんでした
- **macOS は raw キューを廃止しました**（`lpadmin -m raw` は「サポートされていません」と断られます）。
  代わりに `/usr/libexec/cups/backend/usb` を直接呼べば、キューを作らずに送れます
- `lpinfo -v` は**この機械をときどき列挙しません**（送信直後など）。数回試して、
  成功した URI を `~/.cache/craftrobo-uri` に覚えておく形にしてあります
- 問い合わせはキャリッジを動かさないので、材料を入れずに疎通を確認できます

```
ESC ENQ → '0'      状態(レディ)
FG      → 'V5.00'  ファームウェア
```

## ライセンス

MIT
