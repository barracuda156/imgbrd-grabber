#ifndef QT4COMPAT_H
#define QT4COMPAT_H

// Force-included (via -include) into every first-party target of the Qt4
// build. Only contains things that are safe to inject globally: macros and
// small inline definitions backporting Qt5/6 idioms. Class-shaped shims live
// in their own headers next to this one (QUrlQuery, QSaveFile, ...).

#ifdef __cplusplus

#include <QHash>
#include <QMap>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QTextStream>
#include <QUrl>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <utility>

// Q_OS_MACOS (Qt 5.9 spelling of Q_OS_MAC/Q_OS_OSX). The codebase uses the
// modern name in #if blocks; without the alias those branches silently
// compile away on Mac.
#if defined(Q_OS_MAC) && !defined(Q_OS_MACOS)
	#define Q_OS_MACOS
#endif

// std::hash<QString> (Qt 5.14, gated on C++17 there; needed here regardless
// of C++ standard since Qt4 never defines it). Only QString has call sites
// needing this (std::unordered_map<QString, ...> in viewer-window.h); bridges
// to Qt4's own qHash(const QString&) rather than reimplementing a hash.
namespace std
{
	template <>
	struct hash<QString>
	{
		std::size_t operator()(const QString &key) const noexcept { return static_cast<std::size_t>(qHash(key)); }
	};
}

// qsizetype (Qt 5.10). Qt4 container/indexOf APIs are int-based, so ptrdiff_t
// is wider than anything that gets stored in one here.
typedef std::ptrdiff_t qsizetype;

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

// Qt::endl / Qt::flush (Qt 5.14 names for the global QTextStream
// manipulators, which Qt 5.15 deprecated under their unqualified names).
namespace Qt {
	inline QTextStream &endl(QTextStream &stream) { return ::endl(stream); }
	inline QTextStream &flush(QTextStream &stream) { return ::flush(stream); }
}

// QString::toHtmlEscaped (Qt 5.0). A member can't be shimmed onto QString, so
// call sites use this free function instead. Same implementation as Qt5's
// (escapes exactly < > & ").
inline QString toHtmlEscaped(const QString &plain)
{
	QString rich;
	rich.reserve(int(plain.length() * 1.1));
	for (int i = 0; i < plain.length(); ++i) {
		if (plain.at(i) == QLatin1Char('<')) {
			rich += QLatin1String("&lt;");
		} else if (plain.at(i) == QLatin1Char('>')) {
			rich += QLatin1String("&gt;");
		} else if (plain.at(i) == QLatin1Char('&')) {
			rich += QLatin1String("&amp;");
		} else if (plain.at(i) == QLatin1Char('"')) {
			rich += QLatin1String("&quot;");
		} else {
			rich += plain.at(i);
		}
	}
	rich.squeeze();
	return rich;
}

// QUrl::fileName() (Qt 5.2). A member can't be shimmed onto QUrl, so call
// sites use this free function instead. Same as Qt5's: everything after the
// last '/' of the path, which may be empty.
inline QString urlFileName(const QUrl &url)
{
	const QString path = url.path();
	return path.mid(path.lastIndexOf(QLatin1Char('/')) + 1);
}

// QStorageInfo::bytesAvailable() (Qt 5.4). Only the one call site in
// downloads-tab.cpp's drive-full check needs it, so this is a plain free
// function (statvfs()) rather than a QStorageInfo-shaped class. Declared here
// like the other free-function shims above; defined out-of-line in
// qt4diskspace.cpp since it needs <sys/statvfs.h>, which the rest of this
// force-included header deliberately avoids pulling in.
qint64 q4BytesAvailable(const QString &dirPath);

// QMap initializer_list construction (Qt 5.1). A constructor can't be shimmed
// onto Qt4's QMap, so brace-table call sites build through this instead:
//   static const QMap<K, V> m = q4Map<K, V>({{ key, value }, ...});
template <typename K, typename V>
QMap<K, V> q4Map(std::initializer_list<std::pair<K, V>> list)
{
	QMap<K, V> map;
	for (const auto &p : list) {
		map.insert(p.first, p.second);
	}
	return map;
}

// Same gap, QHash<K, V> (Qt 5.1 there too):
//   static const QHash<K, V> m = q4Hash<K, V>({{ key, value }, ...});
template <typename K, typename V>
QHash<K, V> q4Hash(std::initializer_list<std::pair<K, V>> list)
{
	QHash<K, V> hash;
	for (const auto &p : list) {
		hash.insert(p.first, p.second);
	}
	return hash;
}

// QProcess::splitCommand (Qt 5.15), double-quote-only shell splitting (three
// consecutive quotes = a literal quote). A free function, not a QProcess
// member: QProcess is used throughout real production code (functions.cpp,
// exiftool, ffmpeg, image-magick, commands.cpp), so shimming the class itself
// like the isolated single-purpose shims here (QScreen, QSignalSpy) risks
// corrupting other Qt4 headers' view of QProcess in the same translation
// unit - confirmed the hard way with an equivalent QDir attempt that broke
// QFileInfo::dir()'s return type. Used only by functions-test.cpp's
// cross-check against the project's own splitCommand() (which additionally
// supports single quotes and backslash escapes - a separate implementation
// on purpose, not something this should reuse). Ported from Qt5's own
// algorithm (qtbase, BSD/LGPL).
// QSize::scaled() (Qt 5.0). Unlike QPixmap/QImage::scaled() (present in Qt4
// already), Qt4's QSize has no scaled() member at all. Ported from Qt5's own
// algorithm (qtbase, BSD/LGPL).
inline QSize q4ScaledSize(const QSize &size, const QSize &target, Qt::AspectRatioMode mode)
{
	if (mode == Qt::IgnoreAspectRatio || size.isEmpty()) {
		return target;
	}

	bool useHeight;
	const qint64 rw = qint64(target.height()) * qint64(size.width()) / qint64(size.height());

	if (mode == Qt::KeepAspectRatio) {
		useHeight = (rw <= target.width());
	} else { // Qt::KeepAspectRatioByExpanding
		useHeight = (rw >= target.width());
	}

	if (useHeight) {
		return QSize(rw, target.height());
	}
	return QSize(target.width(), qint64(target.width()) * qint64(size.height()) / qint64(size.width()));
}

inline QStringList q4SplitCommand(const QString &command)
{
	QStringList args;
	QString tmp;
	int quoteCount = 0;
	bool inQuote = false;

	for (int i = 0; i < command.size(); ++i) {
		if (command.at(i) == QLatin1Char('"')) {
			++quoteCount;
			if (quoteCount == 3) {
				quoteCount = 0;
				tmp += command.at(i);
			}
			continue;
		}
		if (quoteCount) {
			if (quoteCount == 1) {
				inQuote = !inQuote;
			}
			quoteCount = 0;
		}
		if (!inQuote && command.at(i).isSpace()) {
			if (!tmp.isEmpty()) {
				args += tmp;
				tmp.clear();
			}
		} else {
			tmp += command.at(i);
		}
	}
	if (!tmp.isEmpty()) {
		args += tmp;
	}

	return args;
}

// qlogging.h (Qt 5.0): QMessageLogContext and qInstallMessageHandler, bridged
// onto Qt4's qInstallMsgHandler. Only one handler is live at a time (same as
// Qt); context fields are always null/0 - Qt4 captures no source location or
// category, and the only reader (Logger::messageOutput) handles that.
struct QMessageLogContext
{
	const char *file = nullptr;
	int line = 0;
	const char *function = nullptr;
	const char *category = nullptr;
};

typedef void (*QtMessageHandler)(QtMsgType, const QMessageLogContext &, const QString &);

namespace qt4compat {
	inline QtMessageHandler &currentMessageHandler()
	{
		static QtMessageHandler handler = nullptr;
		return handler;
	}
	inline void messageHandlerBridge(QtMsgType type, const char *message)
	{
		static const QMessageLogContext context;
		const QtMessageHandler handler = currentMessageHandler();
		if (handler != nullptr) {
			handler(type, context, QString::fromLocal8Bit(message));
		}
	}
}

inline QtMessageHandler qInstallMessageHandler(QtMessageHandler handler)
{
	const QtMessageHandler previous = qt4compat::currentMessageHandler();
	qt4compat::currentMessageHandler() = handler;
	qInstallMsgHandler(handler != nullptr ? qt4compat::messageHandlerBridge : nullptr);
	return previous;
}

// Q_ENUM (Qt 5.5): moc4 has no enum reflection; the macro only ever adds
// metadata, so dropping it is safe as long as nothing calls
// QMetaEnum::fromType (nothing in this codebase does).
#ifndef Q_ENUM
	#define Q_ENUM(x)
#endif

#endif // __cplusplus

#endif // QT4COMPAT_H
