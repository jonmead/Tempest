#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Tempitor. Part of Tempest, see LICENSE and NOTICE at the repository root.
#
# Build Tempest HA1UV v1.1.0 (P003U, port of HA1G v1.1.0, P003) from your own stock firmware.
#   usage: ./build.sh /path/to/HA1UV_V1.01.14.002_20260422.bin [OUTDIR] [--test]
# Writes OUTDIR/HA1UV_V1.01.14.002_P003U.bin (default OUTDIR = ./out) and checks that it is
# byte-identical to the released build. --test also runs the emulator checks (unicorn, capstone).
set -e
STOCK=${1:?usage: ./build.sh HA1UV_V1.01.14.002_20260422.bin [OUTDIR]}
OUT=out; TEST=0
for a in "$2" "$3"; do case "$a" in --test) TEST=1;; "") ;; *) OUT=$a;; esac; done
HERE=$(cd "$(dirname "$0")" && pwd)
STOCK=$(cd "$(dirname "$STOCK")" && pwd)/$(basename "$STOCK")
mkdir -p "$OUT"; OUT=$(cd "$OUT" && pwd)
T=$HERE/tools

STOCK_SHA=a56e1ab1fcecfa59a3bced3835afe4cae435abbc0ef5cf3214e70e54ddb076a0
MON_TAFR_SHA=6f4202142afabb6a678dc83337dce5ee52f2eeb6625480f2da86376533ce948d
P003U_SHA=357aba015e97891c0e777cdf21c5e3819e7b5d688bfb7cf659865257ae3e082f

sha() { python3 -c 'import hashlib,sys; print(hashlib.sha256(open(sys.argv[1],"rb").read()).hexdigest())' "$1"; }
check() {
  got=$(sha "$1")
  if [ "$got" != "$2" ]; then echo "FAIL: $1 sha256 $got, expected $2" >&2; exit 1; fi
  echo "  ok  $(basename "$1")  $got"
}

CUSTOM=0
NAME=HA1UV_V1.01.14.002_P003U.bin
if [ "${TEMPEST_CUSTOM_THEME:-}" = 1 ] || [ -n "${TEMPEST_CUSTOM_FONT:-}" ] || [ -n "${TEMPEST_LCARS_KEYPRESS:-}" ] || [ "${TEMPEST_USB_CONTROL:-}" = 1 ] || [ "${TEMPEST_MDC_DOS:-}" = 1 ]; then
  export TEMPEST_CUSTOM_THEME=1
  CUSTOM=1
  NAME=HA1UV_V1.01.14.002_P003U-Custom.bin
fi
if [ "${TEMPEST_DMR_CAPTURE:-}" = 1 ]; then
  export TEMPEST_CUSTOM_THEME=1
  CUSTOM=1
  NAME=HA1UV_Tempest_DMR_Capture.bin
fi
if [ "${TEMPEST_USB_CONTROL:-}" = 1 ]; then NAME=HA1UV_Tempest_USB_Control.bin; fi
NAME=${TEMPEST_ARTIFACT_NAME:-$NAME}
case "$NAME" in
  */*|*\\*|.bin|mon_tafr.bin) echo "Invalid firmware artifact name: $NAME" >&2; exit 1 ;;
  *.bin) ;;
  *) echo "Firmware artifact name must end in .bin: $NAME" >&2; exit 1 ;;
esac
BUILD=$(mktemp -d "$OUT/.build.XXXXXX")
trap 'rm -rf -- "$BUILD"' EXIT
trap 'exit 1' HUP INT TERM
P003U="$BUILD/result/$NAME"
mkdir "$BUILD/result"
CAVE="$BUILD/scope_cave.bin"
TEMPEST_SCOPE_SYMBOLS="$BUILD/scope_cave.sym"
export TEMPEST_SCOPE_SYMBOLS

echo "== stock"
check "$STOCK" $STOCK_SHA

echo "== 1/6 monitor fix + TA/FR display fix"
python3 "$T/build_mon.py"  "$STOCK"       "$BUILD/mon.bin"      >/dev/null
python3 "$T/build_tafr.py" "$BUILD/mon.bin" "$BUILD/mon_tafr.bin" >/dev/null
check "$BUILD/mon_tafr.bin" $MON_TAFR_SHA

echo "== 2/6 compile the add-on (scope.c + glue.S)"
sh "$T/vfo3/scope/make_cave_clang.sh" "$BUILD" >/dev/null

echo "== 3/6 S-meter, band scope, waterfall, menus, themes"
python3 "$T/vfo3/scope/build_scope.py" "$BUILD/mon_tafr.bin" "$BUILD/scope.bin" --cave "$CAVE" >/dev/null

echo "== 4/6 3-VFO screens, 4-decimal display, version Tempest v1.1.0"
python3 "$T/vfo3/build_vfo3.py" "$BUILD/scope.bin" "$BUILD/vfo3.bin" >/dev/null

echo "== 5/6 Tempest boot logo"
HA1UV_IMG="$STOCK" python3 "$T/vfo3/logo/build_logo.py" "$BUILD/vfo3.bin" "$BUILD/logo.bin" \
  --scope-symbols "$TEMPEST_SCOPE_SYMBOLS" >/dev/null

echo "== 6/6 HA1UV: 3-VFO view on a UV radio"
if [ -n "${TEMPEST_CUSTOM_FONT:-}" ]; then
  python3 "$T/vfo3/uv_vfo_count.py" "$BUILD/logo.bin" "$BUILD/custom_code.bin" >/dev/null
  echo "== Custom theme font bank"
  python3 "$T/custom_theme_image.py" "$STOCK" "$BUILD/custom_code.bin" "$TEMPEST_CUSTOM_FONT" "$P003U"
else
  python3 "$T/vfo3/uv_vfo_count.py" "$BUILD/logo.bin" "$P003U" >/dev/null
  echo "== result"
  if [ "$CUSTOM" = 1 ]; then
    echo "  $(basename "$P003U")  $(sha "$P003U")"
  else
    check "$P003U" $P003U_SHA
  fi
fi
if [ -n "${TEMPEST_LCARS_KEYPRESS:-}" ]; then
  python3 "$T/pack_lcars_keypress.py" "$P003U" "$TEMPEST_LCARS_KEYPRESS"
fi
if [ $TEST = 1 ]; then
  echo "== tests"
  run() { if python3 "$@" > "$BUILD/test.log" 2>&1; then echo "  ok  $(basename "$1")"; else cat "$BUILD/test.log"; echo "FAIL: $1" >&2; exit 1; fi; }
  run "$T/verify_mon.py"  "$STOCK"       "$BUILD/mon.bin"
  run "$T/verify_tafr.py" "$BUILD/mon.bin" "$BUILD/mon_tafr.bin"
  run "$T/vfo3/scope/verify_scope.py" "$BUILD/mon_tafr.bin" "$P003U"
  run "$T/vfo3/scope/verify_tone.py" "$P003U"
  run "$T/vfo3/scope/verify_bw.py" "$P003U"
  run "$T/vfo3/verify_hash.py" "$P003U"
  run "$T/vfo3/scope/verify_v3list.py" "$P003U"
  set --
  if [ "$CUSTOM" = 1 ]; then set -- --lcars; fi
  HA1UV_IMG="$STOCK" run "$T/vfo3/logo/verify_logo.py" "$BUILD/vfo3.bin" "$BUILD/logo.bin" "$@"
fi
if [ -n "${TEMPEST_ARTIFACT_NAME:-}" ]; then
  printf '%s  %s\n' "$(sha "$P003U")" "$NAME" > "$P003U.sha256"
  mv -f "$P003U.sha256" "$OUT/$NAME.sha256"
fi
mv -f "$BUILD/mon_tafr.bin" "$OUT/mon_tafr.bin"
mv -f "$P003U" "$OUT/$NAME"
if [ "$CUSTOM" = 1 ]; then
  echo "Built $OUT/$NAME (Custom theme experiment)."
else
  echo "Built $OUT/$NAME (identical to release ha1uv-v1.1.0)."
fi
