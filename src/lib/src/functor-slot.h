#ifndef FUNCTOR_SLOT_H
#define FUNCTOR_SLOT_H

// Qt4 replacement for connecting signals to lambdas (PMF/functor connects are
// Qt5+). The adapter QObjects live in functor-slot.cpp - one concrete class
// per slot signature used in this codebase, because moc4 cannot process
// templated Q_OBJECT classes, and they are deliberately not in this header so
// only lib mocs them once (a header-defined Q_OBJECT would be moc'd into
// every target that includes it and collide at static-link time).
//
// Each connect*Functor() helper parents the adapter to the context object,
// matching Qt5's context-lifetime semantics (disconnect + cleanup when the
// context dies). Pass the sender as context when the original connect had no
// context argument. singleShotFunctor() adapters delete themselves after
// firing.
//
// Helpers are one-per-signature and not overloaded, so lambda ->
// std::function conversion never becomes ambiguous at a call site. Adding a
// signature: new adapter class + helper in functor-slot.cpp, declaration
// here.

#include <functional>
#include <QModelIndex>
#include <QObject>
#include <QSharedPointer>
#include <QString>
#include <QVariant>
#include <QVariantMap>

#include "models/image.h"
#include "monitoring/monitor.h"

class Source;

QObject *connectFunctor(QObject *sender, const char *signal, QObject *context, std::function<void()> fn);
QObject *connectFunctorBool(QObject *sender, const char *signal, QObject *context, std::function<void(bool)> fn);
QObject *connectFunctorBoolBool(QObject *sender, const char *signal, QObject *context, std::function<void(bool, bool)> fn);
QObject *connectFunctorInt(QObject *sender, const char *signal, QObject *context, std::function<void(int)> fn);
QObject *connectFunctorString(QObject *sender, const char *signal, QObject *context, std::function<void(const QString &)> fn);
QObject *connectFunctorProgress(QObject *sender, const char *signal, QObject *context, std::function<void(qint64, qint64)> fn);
QObject *connectFunctorRowsInserted(QObject *sender, const char *signal, QObject *context, std::function<void(const QModelIndex &, int, int)> fn);
QObject *connectFunctorVariantMap(QObject *sender, const char *signal, QObject *context, std::function<void(const QVariantMap &)> fn);
QObject *connectFunctorVariant(QObject *sender, const char *signal, QObject *context, std::function<void(const QVariant &)> fn);
QObject *connectFunctorLoadTags(QObject *sender, const char *signal, QObject *context, std::function<void(Image::LoadTagsResult)> fn);
QObject *connectFunctorImageProgress(QObject *sender, const char *signal, QObject *context, std::function<void(QSharedPointer<Image>, qint64, qint64)> fn);
QObject *connectFunctorMonitorNotify(QObject *sender, const char *signal, QObject *context, std::function<void(const Monitor &, const QString &)> fn);
QObject *connectFunctorSourcePtr(QObject *sender, const char *signal, QObject *context, std::function<void(Source *)> fn);

void singleShotFunctor(int msec, QObject *context, std::function<void()> fn);

#endif // FUNCTOR_SLOT_H
