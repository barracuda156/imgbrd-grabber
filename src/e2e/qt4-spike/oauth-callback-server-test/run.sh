#!/usr/bin/env bash
# WP3.2 — integration test for OAuthCallbackServer against a real Qt4 runtime.
# Binds the real port (58923), drives a real HTTP request through the event
# loop, and tears the server down from inside the callbackReceived handler the
# way OAuth1Login/OAuth2Login do. The "response body arrives despite immediate
# deleteLater" check is load-bearing: it fails if writeResponse() stops
# flush()ing before disconnectFromHost (verified by mutation on Qt 4.8.7).
#
# Usage: QT4_PREFIX=/opt/local ./run.sh
#        (or set QT4_INCLUDE / QT4_LIB / QT4_MOC individually)
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
ROOT="$(cd ../../../.. && pwd)"

QT4_INCLUDE="${QT4_INCLUDE:-${QT4_PREFIX:?set QT4_PREFIX or QT4_INCLUDE/QT4_LIB/QT4_MOC}/include}"
QT4_LIB="${QT4_LIB:-$QT4_PREFIX/lib}"
QT4_MOC="${QT4_MOC:-$QT4_PREFIX/bin/moc}"
OUT="${1:-/tmp/oauth-callback-server-test}"
mkdir -p "$OUT"

"$QT4_MOC" main.cpp -o "$OUT/main.moc"
"$QT4_MOC" "$ROOT/src/lib/src/login/oauth-callback-server.h" -o "$OUT/moc_server.cpp"

g++ -std=c++14 -fPIC \
	-include "$ROOT/src/compat/include/qt4compat.h" \
	-I"$ROOT/src/compat/include" \
	-I"$QT4_INCLUDE" -I"$QT4_INCLUDE/QtCore" -I"$QT4_INCLUDE/QtNetwork" \
	-I"$OUT" -I"$ROOT/src/lib/src" \
	main.cpp "$OUT/moc_server.cpp" \
	"$ROOT/src/lib/src/login/oauth-callback-server.cpp" \
	"$ROOT/src/lib/src/login/oauth1-signature.cpp" \
	"$ROOT/src/compat/src/qrandomgenerator4.cpp" \
	-o "$OUT/cbs-test" \
	-L"$QT4_LIB" -Wl,-rpath,"$QT4_LIB" -lQtCore -lQtNetwork -lcrypto

"$OUT/cbs-test"
