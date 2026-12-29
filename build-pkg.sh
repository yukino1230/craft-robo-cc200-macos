#!/bin/bash
# Craft ROBO CC200-20 用プリンタアプリの配布パッケージを作る
#   ./build-pkg.sh [バージョン]
#
# 先に ./build-pappl-deps.sh でユニバーサルの部品を作っておくこと。
# 無い場合は今の Mac のアーキテクチャ専用のパッケージになる。
#
# 署名と公証は「できるならする」。Developer ID 証明書が無い環境では
# 未署名のパッケージができるだけで、ビルドは失敗しない。
#   CRAFTROBO_NOTARY=<notarytool のプロファイル名>   公証まで行う
#   CRAFTROBO_SIGN_APP= / CRAFTROBO_SIGN_PKG=        証明書を明示する(既定は自動検出)
set -euo pipefail

# 配布物なので、ビルドした Mac の OS が下限にならないようにする。指定しないと
# minos がビルド環境の版になり、それ未満の Mac では動かないものが出来上がる
export MACOSX_DEPLOYMENT_TARGET="${CRAFTROBO_DEPLOY:-11.0}"
VER="${1:-1.0}"
HERE="$(cd "$(dirname "$0")" && pwd)"
BUILD="$HERE/build"
ROOT="$BUILD/payload"
export COPYFILE_DISABLE=1                       # ._ ファイルを作らせない

find_id() { security find-identity -v ${2:-} 2>/dev/null \
              | sed -n "s/.*\"\($1: [^\"]*\)\".*/\1/p" | head -1; }
SIGN_APP="${CRAFTROBO_SIGN_APP:-$(find_id 'Developer ID Application' '-p codesigning')}"
SIGN_PKG="${CRAFTROBO_SIGN_PKG:-$(find_id 'Developer ID Installer')}"
NOTARY="${CRAFTROBO_NOTARY:-}"

# build/ には部品(deps/)も置くので、消すのは作るものだけ
rm -rf "$ROOT" "$BUILD/scripts"; mkdir -p "$ROOT" "$BUILD/scripts"
mkdir -p "$ROOT/usr/local/bin" "$ROOT/usr/local/libexec/craftrobo"

echo "==> プリンタアプリをビルド"
CRAFTROBO_OUT="$ROOT/usr/local/libexec/craftrobo/craftrobopappl" "$HERE/build-pappl.sh"
BIN="$ROOT/usr/local/libexec/craftrobo/craftrobopappl"
chmod 755 "$BIN"
echo "    $(lipo -archs "$BIN" | tr ' ' '/')"

if [ -n "$SIGN_APP" ]; then
  echo "==> 署名: $SIGN_APP"
  # 公証には Hardened Runtime と署名時刻が要る
  codesign --force --options runtime --timestamp --sign "$SIGN_APP" "$BIN"
  codesign --verify --strict "$BIN"
else
  echo "==> Developer ID Application が無いので未署名のままにします"
fi

echo "==> コマンドを配置"
install -m 755 "$HERE/craftrobo"    "$ROOT/usr/local/bin/craftrobo"
install -m 755 "$HERE/craftroboapp" "$ROOT/usr/local/bin/craftroboapp"
install -m 755 "$HERE/ttf2svg.py"   "$ROOT/usr/local/bin/ttf2svg"

echo "==> アイコンを配置"
mkdir -p "$ROOT/usr/local/share/craftrobo/icons"
install -m 644 "$HERE"/icons/icon-*.png "$ROOT/usr/local/share/craftrobo/icons/"

echo "==> 拡張属性を除去"
xattr -cr "$ROOT" 2>/dev/null || true
find "$ROOT" -name '._*' -delete

# postinstall は root で走るので LaunchDaemon になる。ログイン前から動き、
# どのユーザーからも使える。キューまで作るので、入れたらすぐプリンタ一覧に出る
cat > "$BUILD/scripts/postinstall" <<'EOS'
#!/bin/bash
/usr/local/bin/craftroboapp add || true
exit 0
EOS
chmod 755 "$BUILD/scripts/postinstall"

# 入れ直しや削除のときに古い常駐を止める
cat > "$BUILD/scripts/preinstall" <<'EOS'
#!/bin/bash
[ -x /usr/local/bin/craftroboapp ] && /usr/local/bin/craftroboapp stop >/dev/null 2>&1
exit 0
EOS
chmod 755 "$BUILD/scripts/preinstall"

echo "==> パッケージを作成"
PKG="$BUILD/craftrobo-$VER.pkg"
COMP="$BUILD/component"                         # productbuild に渡す中身
rm -rf "$COMP"; mkdir -p "$COMP"
pkgbuild --root "$ROOT" --scripts "$BUILD/scripts" \
         --identifier jp.yukino.craftrobo --version "$VER" \
         --ownership recommended --install-location / \
         "$COMP/craftrobo.pkg" >/dev/null

# pkgbuild だけだと題名も説明も出ない素のパッケージになる。productbuild で
# インストーラの画面を付け、動作条件(macOS 11 以降)も宣言する
RES="$BUILD/resources"
rm -rf "$RES"; mkdir -p "$RES"
cp "$HERE/pkg/welcome.html" "$HERE/pkg/conclusion.html" "$RES/"
cp "$HERE/LICENSE" "$RES/license.txt"
cat > "$BUILD/distribution.xml" <<EOX
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>Craft ROBO CC200-20 プリンタアプリ</title>
  <welcome file="welcome.html" mime-type="text/html"/>
  <license file="license.txt" mime-type="text/plain"/>
  <conclusion file="conclusion.html" mime-type="text/html"/>
  <options customize="never" require-scripts="true" hostArchitectures="arm64,x86_64"/>
  <volume-check><allowed-os-versions><os-version min="$MACOSX_DEPLOYMENT_TARGET"/></allowed-os-versions></volume-check>
  <domains enable_localSystem="true" enable_anywhere="false" enable_currentUserHome="false"/>
  <choices-outline><line choice="default"/></choices-outline>
  <choice id="default" visible="false"><pkg-ref id="jp.yukino.craftrobo"/></choice>
  <pkg-ref id="jp.yukino.craftrobo" version="$VER">craftrobo.pkg</pkg-ref>
</installer-gui-script>
EOX
productbuild --distribution "$BUILD/distribution.xml" \
             --package-path "$COMP" --resources "$RES" \
             "$PKG"

if [ -n "$SIGN_PKG" ]; then
  echo "==> パッケージに署名: $SIGN_PKG"
  productsign --sign "$SIGN_PKG" "$PKG" "$PKG.signed"
  mv "$PKG.signed" "$PKG"
  pkgutil --check-signature "$PKG" | head -3
else
  echo "==> Developer ID Installer が無いので未署名のままにします"
fi

if [ -n "$NOTARY" ]; then
  [ -n "$SIGN_PKG" ] || { echo "公証には Developer ID Installer の署名が要ります"; exit 1; }
  echo "==> 公証に出します(数分かかります)"
  xcrun notarytool submit "$PKG" --keychain-profile "$NOTARY" --wait
  xcrun stapler staple "$PKG"        # 結果を pkg に貼って、オフラインでも通るようにする
  xcrun stapler validate "$PKG"
elif [ -n "$SIGN_PKG" ]; then
  echo "==> 公証はしていません。CRAFTROBO_NOTARY=<プロファイル名> を付けると公証まで行います"
fi

echo
echo "できました: $PKG"
