#!/bin/sh
# Build + run the compat shim tests against Qt4 and pcre2-16.
# Usage: QT4_PREFIX=/path/to/qt4 PCRE2_PREFIX=/path/to/pcre2 ./run-tests.sh
# On the Linux dev box, QT4_PREFIX is the deb-extracted root's /usr and
# QT4_INCLUDES/QT4_LIBS can be overridden for its multiarch layout.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)

QT4_INCLUDES=${QT4_INCLUDES:-"$QT4_PREFIX/include/qt4"}
QT4_LIBS=${QT4_LIBS:-"$QT4_PREFIX/lib"}
PCRE2_INCLUDES=${PCRE2_INCLUDES:-"$PCRE2_PREFIX/include"}
PCRE2_LIBS=${PCRE2_LIBS:-"$PCRE2_PREFIX/lib"}
OUT=${OUT:-/tmp/qt4compat-tests}
mkdir -p "$OUT"

CXX=${CXX:-g++}
CXXFLAGS="-std=c++14 -g -Wall -I$HERE/../include -I$QT4_INCLUDES -I$QT4_INCLUDES/QtCore -I$QT4_INCLUDES/QtGui -I$QT4_INCLUDES/QtScript -I$PCRE2_INCLUDES"
LDFLAGS="-L$QT4_LIBS -L$PCRE2_LIBS -Wl,-rpath,$QT4_LIBS"

$CXX $CXXFLAGS "$HERE/qregularexpression4-test.cpp" "$HERE/../src/qregularexpression4.cpp" \
	-lQtCore -lpcre2-16 $LDFLAGS -o "$OUT/qregularexpression4-test"
"$OUT/qregularexpression4-test"
