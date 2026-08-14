#ifndef QT4COMPAT_QJSENGINE4_H
#define QT4COMPAT_QJSENGINE4_H

// Qt4 backport of the QJSEngine/QJSValue/QJSValueIterator API (QtQml, Qt 5.0)
// over Qt4.8's QtScript (JavaScriptCore r60726). The engines are siblings, so
// the shim is thin; the deliberate semantic repairs are:
//
//  - property() on a missing name: QtScript returns an *invalid* value where
//    QJSValue returns *undefined*. Every property()/call() result is
//    normalized to undefined so the 38 isUndefined() call sites behave.
//  - evaluate()/call() return the thrown value on uncaught exceptions (call
//    sites read .isError() and .property("lineNumber")) and the engine
//    exception state is cleared.
//  - newQObject() ownership follows the Qt6 rule: objects with a QObject
//    parent stay C++-owned (Grabber/console singletons, parented to the
//    engine), parentless objects go to the garbage collector (the per-parse
//    HTML element wrappers - anything else leaks one wrapper per parsed
//    page).
//  - The engine constructor installs the ES5-gap polyfills the WP0.2 spike
//    identified: String.prototype.includes/startsWith/endsWith and a
//    Date.parse fallback for ISO 8601 with offset and milliseconds (E621's
//    timestamp format).

#include <QtScript/QScriptEngine>
#include <QtScript/QScriptValue>
#include <QtScript/QScriptValueIterator>
#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QStringList>
#include <QVariant>

class QJSValue;
typedef QList<QJSValue> QJSValueList;

class QJSValue : public QScriptValue
{
	public:
		QJSValue() : QScriptValue(QScriptValue::UndefinedValue) {}
		QJSValue(const QScriptValue &other) : QScriptValue(other) {}       // NOLINT(google-explicit-constructor)
		QJSValue(SpecialValue value) : QScriptValue(value) {}              // NOLINT(google-explicit-constructor)
		QJSValue(bool value) : QScriptValue(value) {}                      // NOLINT(google-explicit-constructor)
		QJSValue(int value) : QScriptValue(value) {}                       // NOLINT(google-explicit-constructor)
		QJSValue(uint value) : QScriptValue(value) {}                      // NOLINT(google-explicit-constructor)
		QJSValue(double value) : QScriptValue(value) {}                    // NOLINT(google-explicit-constructor)
		QJSValue(const QString &value) : QScriptValue(value) {}            // NOLINT(google-explicit-constructor)
		QJSValue(const char *value) : QScriptValue(QString::fromUtf8(value)) {} // NOLINT(google-explicit-constructor)

		// Qt6 additions over the QScriptValue surface
		bool hasProperty(const QString &name) const
		{ return QScriptValue::property(name).isValid(); }

		bool isCallable() const
		{ return isFunction(); }

		qint32 toInt() const
		{ return toInt32(); }

		quint32 toUInt() const
		{ return toUInt32(); }

		// Shadows returning QJSValue with missing -> undefined normalization
		QJSValue property(const QString &name) const
		{ return normalized(QScriptValue::property(name)); }

		QJSValue property(quint32 arrayIndex) const
		{ return normalized(QScriptValue::property(arrayIndex)); }

		QJSValue prototype() const
		{ return normalized(QScriptValue::prototype()); }

		// const like Qt6's (QScriptValue::call is non-const, but QScriptValue
		// is implicitly shared, so calling through a copy is equivalent)
		QJSValue call(const QJSValueList &args = QJSValueList()) const
		{
			QScriptValueList scriptArgs;
			for (const QJSValue &arg : args) {
				scriptArgs.append(arg);
			}
			QScriptValue self(*this);
			QScriptValue result = self.call(QScriptValue(), scriptArgs);
			QScriptEngine *eng = engine();
			if (eng != nullptr && eng->hasUncaughtException()) {
				result = eng->uncaughtException();
				eng->clearExceptions();
			}
			return normalized(result);
		}

		QJSValue callWithInstance(const QJSValue &instance, const QJSValueList &args = QJSValueList()) const
		{
			QScriptValueList scriptArgs;
			for (const QJSValue &arg : args) {
				scriptArgs.append(arg);
			}
			QScriptValue self(*this);
			QScriptValue result = self.call(instance, scriptArgs);
			QScriptEngine *eng = engine();
			if (eng != nullptr && eng->hasUncaughtException()) {
				result = eng->uncaughtException();
				eng->clearExceptions();
			}
			return normalized(result);
		}

	private:
		static QJSValue normalized(const QScriptValue &value)
		{
			return value.isValid() ? QJSValue(value) : QJSValue(QScriptValue::UndefinedValue);
		}
};
Q_DECLARE_METATYPE(QJSValue)

class QJSEngine : public QScriptEngine
{
	public:
		explicit QJSEngine(QObject *parent = nullptr);

		QJSValue globalObject() const
		{ return QJSValue(QScriptEngine::globalObject()); }

		QJSValue newObject()
		{ return QJSValue(QScriptEngine::newObject()); }

		QJSValue newArray(uint length = 0)
		{ return QJSValue(QScriptEngine::newArray(length)); }

		QJSValue newQObject(QObject *object)
		{
			// Qt6 ownership rule (see header comment)
			const QScriptEngine::ValueOwnership ownership = (object != nullptr && object->parent() != nullptr)
				? QScriptEngine::QtOwnership
				: QScriptEngine::ScriptOwnership;
			return QJSValue(QScriptEngine::newQObject(object, ownership));
		}

		QJSValue evaluate(const QString &program, const QString &fileName = QString(), int lineNumber = 1)
		{
			QScriptValue result = QScriptEngine::evaluate(program, fileName, lineNumber);
			if (hasUncaughtException()) {
				result = uncaughtException();
				clearExceptions();
			}
			return result.isValid() ? QJSValue(result) : QJSValue(QScriptValue::UndefinedValue);
		}

		// Qt4.8's qScriptValueFromValue() routes the QVariant container types
		// through QScriptEnginePrivate::create()/objectFromVariantMap(), which
		// segfaults on big-endian PPC (10.6/ppc: every E-Hentai search died in
		// there converting the image identity map for detailsUrl). The public
		// newObject()/newArray()/setProperty() surface is proven good on that
		// hardware - the site models run on it - so the QVariant family is
		// converted by hand and the template kept only for other types.
		QJSValue toScriptValue(const QVariant &value);
		QJSValue toScriptValue(const QVariantMap &value);
		QJSValue toScriptValue(const QVariantList &value);
		QJSValue toScriptValue(const QStringList &value);

		template <typename T>
		QJSValue toScriptValue(const T &value)
		{ return QJSValue(qScriptValueFromValue(this, value)); }
};

class QJSValueIterator
{
	public:
		explicit QJSValueIterator(const QJSValue &value)
			: m_it(value)
		{}

		bool hasNext() const { return m_it.hasNext(); }
		bool next()
		{
			if (!m_it.hasNext()) {
				return false;
			}
			m_it.next();
			return true;
		}
		QString name() const { return m_it.name(); }
		QJSValue value() const
		{
			const QScriptValue v = m_it.value();
			return v.isValid() ? QJSValue(v) : QJSValue(QScriptValue::UndefinedValue);
		}

	private:
		QScriptValueIterator m_it;
};

#endif // QT4COMPAT_QJSENGINE4_H
