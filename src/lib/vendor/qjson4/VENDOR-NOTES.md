# qjson4 (vendored)

Backport of Qt5's QJson* classes to Qt4, by Evan Teran.
Upstream: https://github.com/eteran/qjson4 @ fceaaf0786a924966cfaba7b23a95742a0a6b547 (2024-01-15)
License: GPL-2.0 (see COPYING)

Local additions: extension-less alias headers (QJsonDocument, QJsonObject,
QJsonArray, QJsonValue, QJsonValueRef, QJsonParseError) so Qt-style
`#include <QJsonObject>` resolves; upstream main.cpp/test.json not imported.
