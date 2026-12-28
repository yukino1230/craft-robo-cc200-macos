#!/bin/bash
# プリンタアプリ(craftrobopappl)をビルドする。
#   ./build-pappl.sh [PAPPL のソースを展開してビルドした場所]
#
# PAPPL は Homebrew に無いのでソースから用意する:
#   curl -LO https://github.com/michaelrsweet/pappl/releases/download/v1.4.12/pappl-1.4.12.tar.gz
#   tar xzf pappl-1.4.12.tar.gz && cd pappl-1.4.12
#   ./configure --disable-shared --disable-libjpeg --disable-libpng && make
#
# PAPPL は TLS に OpenSSL か GnuTLS を要求する(macOS の Security.framework は使えない)。
set -eu

# 配布物なので、ビルドした Mac の OS が下限にならないようにする。指定しないと
# minos がビルド環境の版になり、それ未満の Mac では動かないものが出来上がる
export MACOSX_DEPLOYMENT_TARGET="${CRAFTROBO_DEPLOY:-11.0}"
HERE="$(cd "$(dirname "$0")" && pwd)"
DEPS="$HERE/build/deps"
# 配布用のユニバーサル部品があればそれを使う(build-pappl-deps.sh が作る)
if [ -z "${1:-}" ] && [ -z "${CRAFTROBO_PAPPL:-}" ] && [ -f "$DEPS/pappl/pappl/libpappl.a" ]; then
  PAPPL="$DEPS/pappl"
else
  PAPPL="${1:-${CRAFTROBO_PAPPL:-$HERE/pappl-1.4.12}}"
fi
OUT="${CRAFTROBO_OUT:-$HERE/craftrobopappl}"

[ -f "$PAPPL/pappl/libpappl.a" ] || {
  echo "PAPPL が見つかりません: $PAPPL"
  echo "ビルド済みの PAPPL の場所を引数か CRAFTROBO_PAPPL で指定してください"
  exit 1
}
LIBS=$(sed -n 's/^LIBS[^=]*=//p' "$PAPPL/Makedefs" | head -1)

# Makedefs が覚えている OpenSSL の場所は、brew を更新すると消えている。
# 静的な .a があればそれを使う(他の Mac に配れる実行ファイルになる)
SSL="${CRAFTROBO_OPENSSL:-}"
if [ -z "$SSL" ]; then
  if [ -f "$DEPS/openssl-universal/lib/libssl.a" ]; then
    SSL="$DEPS/openssl-universal"
  else
    SSL="$(brew --prefix openssl@3 2>/dev/null || echo /opt/homebrew/opt/openssl@3)"
  fi
fi
if [ -f "$SSL/lib/libssl.a" ] && [ -f "$SSL/lib/libcrypto.a" ]; then
  LIBS=$(printf '%s' "$LIBS" | sed -e 's/-lssl//g' -e 's/-lcrypto//g' -e 's#-L[^ ]*openssl[^ ]*##g')
  LIBS="$LIBS $SSL/lib/libssl.a $SSL/lib/libcrypto.a"
  echo "OpenSSL を静的にリンクします: $SSL"
fi

# 部品に合わせてアーキテクチャを決める(ユニバーサルの部品ならユニバーサルになる)
ARCHFLAGS=""
for a in $(lipo -archs "$PAPPL/pappl/libpappl.a"); do ARCHFLAGS="$ARCHFLAGS -arch $a"; done
echo "アーキテクチャ:$ARCHFLAGS"

mkdir -p "$(dirname "$OUT")"
clang -O2 -Wall $ARCHFLAGS -o "$OUT" "$HERE/craftrobopappl.c" \
      -I "$PAPPL" $LIBS "$PAPPL/pappl/libpappl.a" \
      -framework CoreFoundation -framework Security
echo "できました: $OUT"
