#ifndef QT4COMPAT_H
#define QT4COMPAT_H

// Force-included (via -include) into every first-party target of the Qt4
// build. Only contains things that are safe to inject globally: macros and
// small inline definitions backporting Qt5/6 idioms. Class-shaped shims live
// in their own headers next to this one (QUrlQuery, QSaveFile, ...).

#ifdef __cplusplus

#include <QString>

// QStringLiteral (Qt 5.0). fromUtf8 keeps source-encoding semantics identical
// to Qt6 (the codebase has UTF-8 literals); the "" str "" trick keeps it
// failing on non-literal arguments, like the real macro.
#ifndef QStringLiteral
	#define QStringLiteral(str) QString::fromUtf8("" str "", int(sizeof(str)) - 1)
#endif

// qAsConst (Qt 5.7)
template <typename T>
inline const T &qAsConst(T &t) { return t; }
template <typename T>
void qAsConst(const T &&) = delete;

// Qt::SkipEmptyParts / Qt::KeepEmptyParts (Qt 5.14) - every use in the
// codebase is a QString::split() argument, so QString::SplitBehavior values
// under the Qt names are a drop-in.
namespace Qt {
	static const QString::SplitBehavior SkipEmptyParts = QString::SkipEmptyParts;
	static const QString::SplitBehavior KeepEmptyParts = QString::KeepEmptyParts;
}

// Q_ENUM (Qt 5.5): moc4 has no enum reflection; the macro only ever adds
// metadata, so dropping it is safe as long as nothing calls
// QMetaEnum::fromType (nothing in this codebase does).
#ifndef Q_ENUM
	#define Q_ENUM(x)
#endif

#endif // __cplusplus

#endif // QT4COMPAT_H
