// Standalone test for the QtScript-backed QJSEngine shim (see run-tests.sh).
// Re-runs the WP0.2 spike checklist *through the shim*, plus the shim-specific
// semantics: property normalization, exception values, iterator behavior,
// newQObject ownership, and the polyfill preamble.
//
// Usage: qjsengine4-test <repo-root>  (reads sites/helper.js + spike fixtures)
#include <QJSEngine>
#include <QJSValue>
#include <QJSValueIterator>
#include <QCoreApplication>
#include <QDateTime>
#include <QFile>
#include <QPointer>
#include <QStringList>
#include <cstdio>

static int failures = 0;
static int checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; \
	std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { ++checks; if (!((a) == (b))) { ++failures; \
	std::printf("FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b); } } while (0)

static QString readFile(const QString &path)
{
	QFile f(path);
	if (!f.open(QFile::ReadOnly | QFile::Text)) {
		std::printf("cannot open %s\n", path.toLocal8Bit().constData());
		return QString();
	}
	return QString::fromUtf8(f.readAll());
}

int main(int argc, char *argv[])
{
	QCoreApplication app(argc, argv);
	const QString root = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString(".");

	QJSEngine engine;

	// 1. Polyfills installed by the constructor
	{
		CHECK(engine.evaluate("'hello world'.includes('lo w')").toBool());
		CHECK(engine.evaluate("'hello'.startsWith('he')").toBool());
		CHECK(engine.evaluate("'hello'.endsWith('llo')").toBool());
		CHECK(!engine.evaluate("'hello'.includes('xyz')").toBool());

		// The E621 format that returned NaN on bare QtScript (WP0.2 item 3)
		const QJSValue ms = engine.evaluate("Date.parse('2024-01-15T05:00:00.000-04:00')");
		CHECK_EQ(qint64(ms.toNumber()), Q_INT64_C(1705309200000));
		// Z-suffix and no-offset forms
		CHECK_EQ(qint64(engine.evaluate("Date.parse('2024-01-15T05:00:00.500Z')").toNumber()), Q_INT64_C(1705294800500));
		// Regular RFC dates must still go through the native parser
		CHECK(!engine.evaluate("isNaN(Date.parse('Mon, 15 Jan 2024 05:00:00 GMT'))").toBool());
	}

	// 2. property() normalization: missing -> undefined (Qt6 semantics)
	{
		QJSValue obj = engine.evaluate("({ a: 1, u: undefined, n: null })");
		CHECK(obj.property("missing").isUndefined());
		CHECK(!obj.property("missing").isNull());
		CHECK(obj.property("u").isUndefined());
		CHECK(obj.property("n").isNull());
		CHECK_EQ(obj.property("a").toInt(), 1);
		CHECK(obj.hasProperty("a"));
		CHECK(obj.hasProperty("u"));      // present-but-undefined
		CHECK(!obj.hasProperty("missing"));
		CHECK(obj.hasProperty("toString")); // prototype chain
	}

	// 3. Exceptions: evaluate returns the thrown value, engine state cleared
	{
		QJSValue err = engine.evaluate("\nthrow new Error('boom')", "test.js");
		CHECK(err.isError());
		CHECK_EQ(err.property("lineNumber").toInt(), 2);
		CHECK(err.toString().contains("boom"));
		CHECK(!engine.hasUncaughtException());

		QJSValue syntax = engine.evaluate("function {", "bad.js");
		CHECK(syntax.isError());

		// call() on a throwing function
		QJSValue thrower = engine.evaluate("(function() { throw new Error('inside'); })");
		CHECK(thrower.isCallable());
		QJSValue result = thrower.call();
		CHECK(result.isError());
		CHECK(result.toString().contains("inside"));
		CHECK(!engine.hasUncaughtException());
	}

	// 4. Iterator
	{
		QJSValue obj = engine.evaluate("({ x: 1, y: 'two', z: [3] })");
		QJSValueIterator it(obj);
		QStringList names;
		while (it.hasNext()) {
			it.next();
			names << it.name();
			CHECK(!it.value().isUndefined());
		}
		names.sort();
		CHECK_EQ(names.join(","), QString("x,y,z"));
	}

	// 5. newQObject ownership: parentless -> GC-owned, parented -> C++-owned
	{
		QPointer<QObject> parentless(new QObject(nullptr));
		QPointer<QObject> parented(new QObject(&engine));
		{
			QJSValue a = engine.newQObject(parentless.data());
			QJSValue b = engine.newQObject(parented.data());
			engine.globalObject().setProperty("tmpA", a);
			engine.globalObject().setProperty("tmpB", b);
		}
		engine.evaluate("tmpA = null; tmpB = null;");
		engine.collectGarbage();
		CHECK(parentless.isNull());   // ScriptOwnership: collected
		CHECK(!parented.isNull());    // QtOwnership: survives
	}

	// 6. helper.js loads and defines the pure-JS Grabber helpers
	{
		engine.evaluate("var Grabber = {}; var console = { log: function(){}, warn: function(){}, error: function(){}, debug: function(){} };");
		const QString helper = readFile(root + "/src/sites/helper.js");
		CHECK(!helper.isEmpty());
		QJSValue result = engine.evaluate(helper, "helper.js");
		if (result.isError()) {
			std::printf("helper.js error at line %d: %s\n",
				result.property("lineNumber").toInt(),
				result.toString().toLocal8Bit().constData());
		}
		CHECK(!result.isError());
		CHECK(engine.evaluate("typeof Grabber.regexToImages").toString() == "function");
		CHECK(engine.evaluate("typeof Grabber.mapFields").toString() == "function");
		CHECK(engine.evaluate("typeof Grabber.parseSearchQuery").toString() == "function");
		// The reserved-word fix in action (metas[key]["default"])
		QJSValue psq = engine.evaluate(
			"Grabber.parseSearchQuery('rating:safe blue_dress', { rating: { field: 'rating', 'default': '' } })");
		CHECK(!psq.isError());
	}

	// 7. JSON-API models end-to-end through the shim (Danbooru + E621),
	// using the wrap hack from javascript-source-engine.cpp:47
	const char *models[][2] = {
		{ "Danbooru (2.0)", "danbooru-posts.json" },
		{ "E621", "e621-posts.json" },
	};
	for (const auto &m : models) {
		const QString modelJs = readFile(root + QString("/src/sites/%1/model.js").arg(QLatin1String(m[0])));
		CHECK(!modelJs.isEmpty());
		QString wrapped = modelJs;
		wrapped.replace("export var source = ", "return ");
		QJSValue source = engine.evaluate("(function() { var window = {}; " + wrapped + " })()", QLatin1String(m[0]));
		if (source.isError()) {
			std::printf("%s model error: %s\n", m[0], source.toString().toLocal8Bit().constData());
		}
		CHECK(!source.isError());
		CHECK(source.hasProperty("name"));
		CHECK(source.property("apis").hasProperty("json"));

		QJSValue parse = source.property("apis").property("json").property("search").property("parse");
		CHECK(parse.isCallable());

		const QString fixture = readFile(root + QString("/src/e2e/qt4-spike/fixtures/%1").arg(QLatin1String(m[1])));
		CHECK(!fixture.isEmpty());
		QJSValue parsed = parse.call(QJSValueList() << QJSValue(fixture) << QJSValue(1));
		if (parsed.isError()) {
			std::printf("%s parse error: %s\n", m[0], parsed.toString().toLocal8Bit().constData());
		}
		CHECK(!parsed.isError());
		CHECK(parsed.hasProperty("images"));
		const int count = parsed.property("images").property("length").toInt();
		std::printf("  %s: %d images parsed\n", m[0], count);
		CHECK(count == 20);
		// Sanity: first image has an id and md5-or-url
		QJSValue first = parsed.property("images").property(quint32(0));
		CHECK(first.property("id").toInt() > 0);
	}

	// 7b. toVariant round-trips of nested arrays/objects (bridge hand-off)
	{
		QJSValue nested = engine.evaluate("({ list: [1, 'two', { deep: true }], num: 3.5, s: 'str' })");
		const QVariant var = nested.toVariant();
		const QVariantMap map = var.toMap();
		CHECK_EQ(map.value("num").toDouble(), 3.5);
		CHECK_EQ(map.value("s").toString(), QString("two").replace("two", "str"));
		const QVariantList list = map.value("list").toList();
		CHECK_EQ(list.count(), 3);
		CHECK_EQ(list.at(0).toInt(), 1);
		CHECK_EQ(list.at(1).toString(), QString("two"));
		CHECK(list.at(2).toMap().value("deep").toBool());
	}

	// 7c. toScriptValue: the manual QVariant-family conversion that bypasses
	// QScriptEnginePrivate::objectFromVariantMap (crashed on ppc/10.6 - every
	// E-Hentai search died converting the identity map in detailsUrl)
	{
		QJSValue empty = engine.toScriptValue(QVariantMap());
		CHECK(empty.isObject());

		QVariantMap map;
		map.insert("str", QString("value"));
		map.insert("num", 3.5);
		map.insert("big", Q_INT64_C(4294967296));
		map.insert("flag", true);
		map.insert("nothing", QVariant());
		map.insert("list", QVariantList() << 1 << QString("two"));
		QVariantMap sub;
		sub.insert("deep", 7);
		map.insert("sub", sub);
		map.insert("when", QDateTime(QDate(2024, 1, 15), QTime(5, 0, 0), Qt::UTC));

		engine.globalObject().setProperty("conv", engine.toScriptValue(map));
		CHECK_EQ(engine.evaluate("conv.str").toString(), QString("value"));
		CHECK_EQ(engine.evaluate("conv.num").toNumber(), 3.5);
		CHECK_EQ(qint64(engine.evaluate("conv.big").toNumber()), Q_INT64_C(4294967296));
		CHECK(engine.evaluate("conv.flag === true").toBool());
		CHECK(engine.evaluate("conv.nothing === undefined").toBool());
		CHECK(engine.evaluate("conv.list instanceof Array").toBool());
		CHECK_EQ(engine.evaluate("conv.list.length").toInt(), 2);
		CHECK_EQ(engine.evaluate("conv.list[1]").toString(), QString("two"));
		CHECK_EQ(engine.evaluate("conv.sub.deep").toInt(), 7);
		CHECK(engine.evaluate("conv.when instanceof Date").toBool());
		CHECK_EQ(qint64(engine.evaluate("conv.when.getTime()").toNumber()), Q_INT64_C(1705294800000));

		engine.globalObject().setProperty("convList", engine.toScriptValue(QStringList() << "a" << "b"));
		CHECK(engine.evaluate("convList instanceof Array").toBool());
		CHECK_EQ(engine.evaluate("convList.join('-')").toString(), QString("a-b"));

		// The detailsUrl shape: converted map passed as a call() argument
		QJSValue fn = engine.evaluate("(function(identity) { return typeof identity === 'object' && identity.sub.deep === 7; })");
		CHECK(fn.call(QJSValueList() << engine.toScriptValue(map)).toBool());
	}

	// 8. E621's created_at goes through Date.parse: with the polyfill it must
	// be a number, not NaN (WP0.2's known non-fatal wart, now fixed)
	{
		const QString modelJs = readFile(root + "/src/sites/E621/model.js");
		QString wrapped = modelJs;
		wrapped.replace("export var source = ", "return ");
		QJSValue source = engine.evaluate("(function() { var window = {}; " + wrapped + " })()", "E621");
		QJSValue parse = source.property("apis").property("json").property("search").property("parse");
		const QString fixture = readFile(root + "/src/e2e/qt4-spike/fixtures/e621-posts.json");
		QJSValue parsed = parse.call(QJSValueList() << QJSValue(fixture) << QJSValue(1));
		QJSValue createdAt = parsed.property("images").property(quint32(0)).property("created_at");
		CHECK(!createdAt.isUndefined());
		const double v = createdAt.toNumber();
		CHECK(v == v); // not NaN
		CHECK(v > 1000000000.0); // plausible epoch seconds or ms
	}

	std::printf("%d checks, %d failures\n", checks, failures);
	return failures == 0 ? 0 : 1;
}
