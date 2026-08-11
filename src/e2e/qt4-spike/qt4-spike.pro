# WP0.2 spike — standalone Qt4 QtScript harness (not part of the main CMake tree,
# which still targets Qt6). Build directly with Qt4's qmake:
#
#   $QT4_PREFIX/bin/qmake qt4-spike.pro && make
#   ./qt4-spike-runner /path/to/imgbrd-grabber
#
# See README.md in this directory for the checklist this covers.

QT       = core script
QT      -= gui

CONFIG   += console
CONFIG   -= app_bundle

TEMPLATE = app
TARGET   = qt4-spike-runner

SOURCES += main.cpp
