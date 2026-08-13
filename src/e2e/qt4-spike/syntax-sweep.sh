#!/usr/bin/env bash
# WP3.3 syntax sweep: g++ -fsyntax-only over every lib+cli TU against real
# Qt 4.8.7 headers, replicating the CMake flags (compat force-include,
# defines, include dirs). Catches API misuse that moc4-sweep.sh and
# connect-tool.py can't see.
#
# Usage: syntax-sweep.sh [outdir]
#   QT4ROOT=<prefix> overrides the Qt4 header tree
#   (default ~/barracuda/qt4root/usr/include/qt4; get one via the dpkg -x
#   trick in README.md).
#
# Parallelism is deliberately 2: the reference box has 1 core / 1 GB RAM and
# a 12-way run OOM-killed its supervising session twice (2026-08-12).
set -u
R=$(cd "$(dirname "$0")/../../.." && pwd)
QT4="${QT4ROOT:-$HOME/barracuda/qt4root/usr/include/qt4}"
OUT="${1:-$R/build-sweep}"
mkdir -p "$OUT/gen/catch2" && rm -f "$OUT"/*.err "$OUT"/summary.txt

# Stubs for generated files the real build produces: empty .moc for the two
# TUs that include their own moc output (harmless under -fsyntax-only), and a
# defaults-materialized catch_user_config.hpp (normally done by Catch2's
# CMake configure_file).
touch "$OUT/gen/ganalytics.moc" "$OUT/gen/functor-slot.moc"
sed -e 's/@CATCH_CONFIG_DEFAULT_REPORTER@/console/' \
    -e 's/@CATCH_CONFIG_CONSOLE_WIDTH@/80/' \
    -e 's/#cmakedefine \([A-Z_0-9]*\)\( @[A-Z_0-9]*@\)\?/\/* #undef \1 *\//' \
    "$R/src/tests/vendor/catch/src/catch2/catch_user_config.hpp.in" > "$OUT/gen/catch2/catch_user_config.hpp"

# QT_*_LIB: real CMake defines one per linked Qt4 module (Qt4Macros.cmake,
# mirroring what qmake itself would define). Several source files gate GUI
# fallback code behind '#ifdef QT_GUI_LIB' (e.g. vendor/ganalytics.cpp's
# QScreen/QGuiApplication block) - omitting these here doesn't fail the
# check, it silently skips the guarded code instead, which is worse: WP3.3's
# "212/212 clean" missed a real QScreen compile error this way (found by the
# real build in WP3.4). Keep this list in sync with lib/CMakeLists.txt's
# find_package(Qt4 ... ) module list.
DEFS=(-DVERSION='"7.13.0"' -DVERSION_PLATFORM='"x64"'
  -DPROJECT_WEBSITE_URL='"https://www.bionus.org/imgbrd-grabber"'
  -DPROJECT_GITHUB_URL='"https://github.com/Bionus/imgbrd-grabber"'
  -DPROJECT_DONATE_PAYPAL_URL='"x"' -DPROJECT_DONATE_PATREON_URL='"x"'
  -DSOURCE_ISSUES_URL='"x"' -DPREFIX='"/usr/local"'
  -DQT_CORE_LIB -DQT_GUI_LIB -DQT_NETWORK_LIB -DQT_SCRIPT_LIB -DQT_SQL_LIB -DQT_XML_LIB)
QINC=(-isystem "$QT4" -isystem "$QT4/QtCore" -isystem "$QT4/QtGui" -isystem "$QT4/QtNetwork"
  -isystem "$QT4/QtScript" -isystem "$QT4/QtSql" -isystem "$QT4/QtXml")
COMMON=(-std=c++14 -fsyntax-only -fPIC -include "$R/src/compat/include/qt4compat.h"
  -I"$R/src/compat/include" -I"$R/src/lib/vendor/qjson4" -I"$OUT/gen" "${QINC[@]}" "${DEFS[@]}")
LIBINC=(-I"$R/src/lib/src" -I"$R/src/lib" -I"$R/src/lib/vendor/lexbor/source")
CLIINC=(-I"$R/src/cli/src" -I"$R/src/lib/src" -I"$R/src" -I"$R/src/cli" -I"$R/src/cli/vendor/qcommandlineparser"
  -I"$R/src/tests/src" -I"$R/src/tests" -I"$R/src/tests/vendor/catch/src")

check() {
  local f=$1; shift
  local safe; safe=$(echo "${f#$R/src/}" | tr '/' '_')
  local err
  err=$(nice -n 15 g++ "${COMMON[@]}" "$@" "$f" 2>&1 | grep -E "error:|fatal error:")
  if [ -n "$err" ]; then
    printf '%s\n' "$err" > "$OUT/$safe.err"
    echo "FAIL $(printf '%s' "$err" | grep -c .) ${f#$R/src/}"
  else
    echo "OK 0 ${f#$R/src/}"
  fi
}

{
  find "$R/src/lib/src" "$R/src/lib/vendor" -name "*.cpp" | grep -v lexbor | sed 's/^/LIB /'
  find "$R/src/cli" -name "*.cpp" | sed 's/^/CLI /'
} | sort -k2 > "$OUT/filelist.txt"

n=0
while read -r kind f; do
  if [ "$kind" = LIB ]; then check "$f" "${LIBINC[@]}" &
  else check "$f" "${CLIINC[@]}" -DCLI=1 & fi
  n=$((n+1)); [ $((n % 2)) -eq 0 ] && wait
done < "$OUT/filelist.txt" > "$OUT/summary.raw"
wait

sort -rn -k2 "$OUT/summary.raw" | sort -s -k1,1 > "$OUT/summary.txt"
total=$(wc -l < "$OUT/filelist.txt")
fails=$(grep -c "^FAIL" "$OUT/summary.txt")
echo "== $((total-fails))/$total OK, $fails failing TUs =="
grep "^FAIL" "$OUT/summary.txt" | sort -rn -k2 | head -50
