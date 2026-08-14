#include "qjsengine4.h"


static QScriptValue jsValueToScriptValue(QScriptEngine *engine, const QJSValue &value)
{
	Q_UNUSED(engine)
	return value;
}

static void jsValueFromScriptValue(const QScriptValue &value, QJSValue &out)
{
	out = QJSValue(value);
}

// ES5 gaps of QtScript's JSC r60726 snapshot, found by the WP0.2 spike:
// three ES2015 String methods the site scripts use, and Date.parse on
// ISO 8601 with sub-second precision and/or a UTC offset (E621 timestamps:
// "2024-01-15T05:00:00.000-04:00" parsed to NaN without this).
static const char *POLYFILL_PREAMBLE =
	"(function() {"
	"    if (!String.prototype.includes) {"
	"        String.prototype.includes = function(search, start) {"
	"            return this.indexOf(search, start || 0) !== -1;"
	"        };"
	"    }"
	"    if (!String.prototype.startsWith) {"
	"        String.prototype.startsWith = function(search, pos) {"
	"            pos = pos || 0;"
	"            return this.substring(pos, pos + search.length) === search;"
	"        };"
	"    }"
	"    if (!String.prototype.endsWith) {"
	"        String.prototype.endsWith = function(search, end) {"
	"            if (end === undefined || end > this.length) { end = this.length; }"
	"            return this.substring(end - search.length, end) === search;"
	"        };"
	"    }"
	"    var isoRe = /^(\\d{4})-(\\d{2})-(\\d{2})(?:[T ](\\d{2}):(\\d{2})(?::(\\d{2})(?:\\.(\\d{1,3})\\d*)?)?(Z|[+-]\\d{2}:?\\d{2})?)?$/;"
	"    var origParse = Date.parse;"
	"    Date.parse = function(str) {"
	"        var r = origParse(str);"
	"        if (!isNaN(r) || typeof str !== 'string') { return r; }"
	"        var m = isoRe.exec(str.replace(/^\\s+|\\s+$/g, ''));"
	"        if (!m) { return r; }"
	"        var ms = m[7] ? parseInt((m[7] + '00').slice(0, 3), 10) : 0;"
	"        var t = Date.UTC(+m[1], +m[2] - 1, +m[3], +(m[4] || 0), +(m[5] || 0), +(m[6] || 0), ms);"
	"        var off = m[8];"
	"        if (off && off !== 'Z') {"
	"            off = off.replace(':', '');"
	"            var sign = off.charAt(0) === '-' ? -1 : 1;"
	"            var minutes = parseInt(off.substr(1, 2), 10) * 60 + parseInt(off.substr(3, 2), 10);"
	"            t -= sign * minutes * 60000;"
	"        }"
	"        return t;"
	"    };"
	"})();";


QJSValue QJSEngine::toScriptValue(const QVariant &value)
{
	switch (value.type()) {
		case QVariant::Invalid:
			return QJSValue(QScriptValue::UndefinedValue);
		case QVariant::Bool:
			return QJSValue(value.toBool());
		case QVariant::Int:
			return QJSValue(value.toInt());
		case QVariant::UInt:
			return QJSValue(value.toUInt());
		case QVariant::LongLong:
		case QVariant::ULongLong:
		case QVariant::Double:
			return QJSValue(value.toDouble());
		case QVariant::Char:
			return QJSValue(QString(value.toChar()));
		case QVariant::String:
			return QJSValue(value.toString());
		case QVariant::StringList:
			return toScriptValue(value.toStringList());
		case QVariant::List:
			return toScriptValue(value.toList());
		case QVariant::Map:
			return toScriptValue(value.toMap());
		case QVariant::Date:
		case QVariant::DateTime:
			return QJSValue(newDate(value.toDateTime()));
		default:
			return QJSValue(qScriptValueFromValue(this, value));
	}
}

QJSValue QJSEngine::toScriptValue(const QVariantMap &value)
{
	QJSValue obj = newObject();
	for (auto it = value.constBegin(); it != value.constEnd(); ++it) {
		obj.setProperty(it.key(), toScriptValue(it.value()));
	}
	return obj;
}

QJSValue QJSEngine::toScriptValue(const QVariantList &value)
{
	QJSValue arr = newArray(static_cast<uint>(value.count()));
	for (int i = 0; i < value.count(); ++i) {
		arr.setProperty(static_cast<quint32>(i), toScriptValue(value.at(i)));
	}
	return arr;
}

QJSValue QJSEngine::toScriptValue(const QStringList &value)
{
	QJSValue arr = newArray(static_cast<uint>(value.count()));
	for (int i = 0; i < value.count(); ++i) {
		arr.setProperty(static_cast<quint32>(i), QJSValue(value.at(i)));
	}
	return arr;
}


QJSEngine::QJSEngine(QObject *parent)
	: QScriptEngine(parent)
{
	// Marshal QJSValue through the QObject bridge (Q_INVOKABLE returns/args):
	// QtScript only special-cases QScriptValue itself, subclasses go through
	// the metatype system.
	qScriptRegisterMetaType<QJSValue>(this, jsValueToScriptValue, jsValueFromScriptValue);

	QScriptEngine::evaluate(QString::fromLatin1(POLYFILL_PREAMBLE), QLatin1String("<qt4compat-polyfills>"));
	if (hasUncaughtException()) {
		qWarning("qt4compat: polyfill preamble failed: %s",
			uncaughtException().toString().toLocal8Bit().constData());
		clearExceptions();
	}
}
