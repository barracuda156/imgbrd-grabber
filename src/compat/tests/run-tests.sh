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

$CXX $CXXFLAGS "$HERE/compat-misc-test.cpp" \
	"$HERE/../src/qstandardpaths4.cpp" "$HERE/../src/qsavefile4.cpp" \
	"$HERE/../src/qtimezone4.cpp" "$HERE/../src/qrandomgenerator4.cpp" \
	"$HERE/../src/qt4diskspace.cpp" \
	-lQtCore -lQtGui -lcrypto $LDFLAGS -o "$OUT/compat-misc-test"
"$OUT/compat-misc-test"

REPO_ROOT=${REPO_ROOT:-"$HERE/../../.."}
$CXX $CXXFLAGS "$HERE/qjsengine4-test.cpp" "$HERE/../src/qjsengine4.cpp" \
	-lQtCore -lQtScript $LDFLAGS -o "$OUT/qjsengine4-test"
"$OUT/qjsengine4-test" "$REPO_ROOT"

# QKeySequenceEdit: compile+link check only (needs a display to run).
# moc4 must be on PATH or in $QT4_BINS.
QT4_BINS=${QT4_BINS:-"$QT4_PREFIX/bin"}
"$QT4_BINS/moc" "$HERE/../include/qkeysequenceedit.h" -o "$OUT/moc_qkeysequenceedit.cpp"
$CXX $CXXFLAGS -c "$HERE/../src/qkeysequenceedit4.cpp" -o "$OUT/qkeysequenceedit4.o"
$CXX $CXXFLAGS -c "$OUT/moc_qkeysequenceedit.cpp" -o "$OUT/moc_qkeysequenceedit.o"
echo "QKeySequenceEdit: compiles + mocs OK"
