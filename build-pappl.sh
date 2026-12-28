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
HERE="$(cd "$(dirname "$0")" && pwd)"
PAPPL="${1:-${CRAFTROBO_PAPPL:-$HERE/pappl-1.4.12}}"
OUT="${CRAFTROBO_OUT:-$HERE/craftrobopappl}"

[ -f "$PAPPL/pappl/libpappl.a" ] || {
  echo "PAPPL が見つかりません: $PAPPL"
  echo "ビルド済みの PAPPL の場所を引数か CRAFTROBO_PAPPL で指定してください"
  exit 1
}
LIBS=$(sed -n 's/^LIBS[^=]*=//p' "$PAPPL/Makedefs" | head -1)

# Makedefs が覚えている OpenSSL の場所は、brew を更新すると消えている。
# 静的な .a があればそれを使う(他の Mac に配れる実行ファイルになる)
SSL="${CRAFTROBO_OPENSSL:-$(brew --prefix openssl@3 2>/dev/null || echo /opt/homebrew/opt/openssl@3)}"
if [ -f "$SSL/lib/libssl.a" ] && [ -f "$SSL/lib/libcrypto.a" ]; then
  LIBS=$(printf '%s' "$LIBS" | sed -e 's/-lssl//g' -e 's/-lcrypto//g' -e 's#-L[^ ]*openssl[^ ]*##g')
  LIBS="$LIBS $SSL/lib/libssl.a $SSL/lib/libcrypto.a"
  echo "OpenSSL を静的にリンクします: $SSL"
fi

clang -O2 -Wall -o "$OUT" "$HERE/craftrobopappl.c" \
      -I "$PAPPL" $LIBS "$PAPPL/pappl/libpappl.a" \
      -framework CoreFoundation -framework Security
echo "できました: $OUT"
