# QCommandLineParser / QCommandLineOption (vendored)

Qt 5.5.1's QtCore command-line parser (LGPL, (C) The Qt Company), backported
to build against Qt 4.8 for the qt4-port branch. Qt4 has no QCommandLineParser
at all; the pre-existing vendor/qcommandlinecommandparser only *extends* it
with subcommands and therefore needs the real classes underneath.

Local changes against v5.5.1:
- parser.h includes "qcommandlineoption.h" directly (not QtCore/...)
- Q_NORETURN defined empty when absent (Qt4 has no such macro)
- Q_DECLARE_SHARED(QCommandLineOption) dropped (Qt4's variant expects
  isDetached()/data_ptr())
- QHash cbegin/cend -> constBegin/constEnd; QString::midRef -> mid
