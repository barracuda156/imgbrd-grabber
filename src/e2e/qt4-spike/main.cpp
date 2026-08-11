// WP0.2 spike harness — see README.md for the checklist this implements.
// Deliberately written in plain C++03: this exercises Qt4's QtScript module,
// not the C++11/14 language-support question (that's WP0.1/WP1.1's problem).

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QScriptEngine>
#include <QScriptValue>
#include <QScriptValueIterator>
#include <QScriptValueList>
#include <QString>
#include <QStringList>
#include <QTextStream>
#include <QVector>

struct CheckResult
{
	QString name;
	bool pass;
	QString detail;
};

static QTextStream out(stdout);
static QTextStream errOut(stderr);

static bool readFile(const QString &path, QString *contents)
{
	QFile f(path);
	if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
		return false;
	}
	*contents = QString::fromUtf8(f.readAll());
	return true;
}

// Mirrors the exact wrap hack in javascript-source-engine.cpp:47.
static QString wrapModelSource(const QByteArray &rawFile)
{
	QByteArray body = rawFile;
	body.replace("export var source = ", "return ");
	return QString::fromUtf8("(function() { var window = {}; ") + QString::fromUtf8(body) + QString::fromUtf8(" })()");
}

static QString describeException(QScriptEngine &engine, const QScriptValue &result)
{
	QString detail = QString("message=%1 lineNumber=%2")
		.arg(result.toString())
		.arg(result.property("lineNumber").toString());
	if (engine.hasUncaughtException()) {
		detail += QString(" | engine.uncaughtExceptionLineNumber()=%1").arg(engine.uncaughtExceptionLineNumber());
		engine.clearExceptions();
	}
	return detail;
}


// 1. JSON.parse/JSON.stringify round-trip on a real Danbooru API response.
static CheckResult check1_jsonRoundTrip(const QString &repoRoot)
{
	CheckResult r;
	r.name = QString("1. JSON.parse/stringify round-trip (Danbooru fixture)");

	QString fixture;
	if (!readFile(repoRoot + "/src/e2e/qt4-spike/fixtures/danbooru-posts.json", &fixture)) {
		r.pass = false;
		r.detail = "could not read fixtures/danbooru-posts.json";
		return r;
	}

	QScriptEngine engine;
	engine.globalObject().setProperty("__fixture", QScriptValue(fixture));
	QScriptValue result = engine.evaluate(
		"(function() {"
		"  var parsed = JSON.parse(__fixture);"
		"  if (!Array.isArray(parsed)) return 'FAIL:not-an-array';"
		"  var str1 = JSON.stringify(parsed);"
		"  var reparsed = JSON.parse(str1);"
		"  var str2 = JSON.stringify(reparsed);"
		"  if (str1 !== str2) return 'FAIL:round-trip-mismatch';"
		"  if (typeof parsed[0].id !== 'number') return 'FAIL:id-not-number';"
		"  return 'OK:' + parsed.length;"
		"})()");

	if (engine.hasUncaughtException() || result.isError()) {
		r.pass = false;
		r.detail = "exception: " + describeException(engine, result);
		return r;
	}

	const QString outStr = result.toString();
	r.pass = outStr.startsWith("OK:");
	r.detail = outStr;
	return r;
}

// 2. Object.keys, Array.isArray, Object.defineProperty, object-literal getters.
static CheckResult check2_es5Features()
{
	CheckResult r;
	r.name = "2. Object.keys / Array.isArray / Object.defineProperty / getters";

	QScriptEngine engine;
	QScriptValue result = engine.evaluate(
		"(function() {"
		"  var obj = { a: 1, b: 2 };"
		"  var keys = Object.keys(obj);"
		"  if (keys.length !== 2) return 'FAIL:Object.keys-length';"
		"  if (keys.indexOf('a') === -1 || keys.indexOf('b') === -1) return 'FAIL:Object.keys-contents';"
		"  if (!Array.isArray([1, 2, 3])) return 'FAIL:Array.isArray-true-case';"
		"  if (Array.isArray('nope')) return 'FAIL:Array.isArray-false-case';"
		"  var target = {};"
		"  Object.defineProperty(target, 'x', { value: 42, writable: false, enumerable: true, configurable: true });"
		"  if (target.x !== 42) return 'FAIL:Object.defineProperty-value';"
		"  var getterObj = { get computed() { return 1 + 1; } };"
		"  if (getterObj.computed !== 2) return 'FAIL:object-literal-getter';"
		"  return 'OK';"
		"})()");

	if (engine.hasUncaughtException() || result.isError()) {
		r.pass = false;
		r.detail = "exception: " + describeException(engine, result);
		return r;
	}

	r.pass = (result.toString() == "OK");
	r.detail = result.toString();
	return r;
}

// 3. Date.parse on E621's ISO-with-offset-and-milliseconds format.
static CheckResult check3_dateParse()
{
	CheckResult r;
	r.name = "3. Date.parse(\"2024-01-15T05:00:00.000-04:00\")";

	// Expected value computed independently (Python: datetime with tzinfo=-04:00,
	// .timestamp()*1000): 2024-01-15T05:00:00.000-04:00 == 2024-01-15T09:00:00.000Z.
	const qint64 expectedMs = 1705309200000LL;

	QScriptEngine engine;
	QScriptValue result = engine.evaluate("Date.parse(\"2024-01-15T05:00:00.000-04:00\")");

	if (engine.hasUncaughtException() || result.isError()) {
		r.pass = false;
		r.detail = "exception: " + describeException(engine, result);
		return r;
	}

	const double gotMs = result.toNumber();
	const bool isNaN = !(gotMs == gotMs); // NaN is the only double that compares unequal to itself
	r.pass = !isNaN && (qint64)gotMs == expectedMs;
	r.detail = QString("got=%1 expected=%2").arg(gotMs, 0, 'f', 0).arg(expectedMs);
	return r;
}

// 4. Thrown, uncaught exception exposes a usable "lineNumber" property.
static CheckResult check4_exceptionLineNumber()
{
	CheckResult r;
	r.name = "4. Uncaught exception -> result.property(\"lineNumber\")";

	QScriptEngine engine;
	// Line 1: function decl: Line 2: throw. Line 3: call (this is where the
	// exception actually propagates from, per ECMA-262 uncaught-exception line
	// reporting -- we check both to characterize the real behavior).
	const QString program =
		"function f() {\n"
		"  throw new Error('boom');\n"
		"}\n"
		"f();\n";
	QScriptValue result = engine.evaluate(program);

	if (!engine.hasUncaughtException() && !result.isError()) {
		r.pass = false;
		r.detail = "no exception was raised at all (expected one)";
		return r;
	}

	const QScriptValue lineNumberProp = result.property("lineNumber");
	const bool hasUsableLineNumber = lineNumberProp.isValid() && !lineNumberProp.isUndefined() && lineNumberProp.isNumber();

	r.pass = result.isError() && hasUsableLineNumber;
	r.detail = QString("isError=%1 lineNumber-property=%2 (valid=%3) engine.uncaughtExceptionLineNumber()=%4 message=%5")
		.arg(result.isError() ? "true" : "false")
		.arg(lineNumberProp.toString())
		.arg(hasUsableLineNumber ? "true" : "false")
		.arg(engine.hasUncaughtException() ? QString::number(engine.uncaughtExceptionLineNumber()) : QString("n/a"))
		.arg(result.toString());
	engine.clearExceptions();
	return r;
}

// 5. "use strict" prologue is tolerated as a no-op.
static CheckResult check5_useStrict()
{
	CheckResult r;
	r.name = "5. 'use strict' prologue tolerated";

	QScriptEngine engine;
	QScriptValue result = engine.evaluate("'use strict';\nvar answer = 42;\nanswer;");

	if (engine.hasUncaughtException() || result.isError()) {
		r.pass = false;
		r.detail = "exception: " + describeException(engine, result);
		return r;
	}

	r.pass = result.isNumber() && result.toInt32() == 42;
	r.detail = QString("result=%1").arg(result.toString());
	return r;
}

// Sets up an engine the same way js-helpers.cpp's buildJsEngine() does, minus
// the native Grabber QObject (regexMatches/parseHTML/parseXML/htmlDecode are
// out of scope here per the WP -- only the pure-JS Grabber.* functions that
// helper.js itself attaches are needed for the two JSON-only sites below).
static bool buildHelperEngine(const QString &repoRoot, QScriptEngine *engine, QString *errorDetail)
{
	QScriptValue global = engine->globalObject();
	global.setProperty("Grabber", engine->newObject());
	global.setProperty("console", engine->evaluate(
		"({ debug: function() {}, error: function() {}, info: function() {}, log: function() {}, warn: function() {} })"));

	QString helperJs;
	if (!readFile(repoRoot + "/src/sites/helper.js", &helperJs)) {
		*errorDetail = "could not read src/sites/helper.js (did you run `cd src/sites && npm install && npm run build`?)";
		return false;
	}

	QScriptValue result = engine->evaluate(helperJs, repoRoot + "/src/sites/helper.js");
	if (engine->hasUncaughtException() || result.isError()) {
		*errorDetail = "exception: " + describeException(*engine, result);
		return false;
	}
	return true;
}

// 6. Compiled helper.js loads cleanly against a bare Grabber={}/console stub.
static CheckResult check6_helperJsLoads(const QString &repoRoot)
{
	CheckResult r;
	r.name = "6. Compiled helper.js loads without error";

	QScriptEngine engine;
	QString errorDetail;
	if (!buildHelperEngine(repoRoot, &engine, &errorDetail)) {
		r.pass = false;
		r.detail = errorDetail;
		return r;
	}

	QScriptValue check = engine.evaluate(
		"(function() {"
		"  var fns = ['mapFields', 'regexToImages', 'regexToTags', 'regexToConst', 'pageUrl', 'makeArray', 'typedXML'];"
		"  for (var i = 0; i < fns.length; i++) {"
		"    if (typeof Grabber[fns[i]] !== 'function') return 'FAIL:missing:' + fns[i];"
		"  }"
		"  return 'OK';"
		"})()");
	r.pass = (check.toString() == "OK") && !engine.hasUncaughtException();
	r.detail = check.toString();
	return r;
}

// 7. Two JSON-based models (Danbooru, E621), end to end: wrap hack -> evaluate
// -> apis.json.search.parse(fixture). Grabber.regexMatches-dependent sites are
// explicitly out of scope (exercised after WP2.3).
static CheckResult check7_modelEndToEnd(const QString &repoRoot, const QString &siteName, const QString &modelRelPath, const QString &fixtureRelPath)
{
	CheckResult r;
	r.name = QString("7. %1 end-to-end (wrap hack -> apis.json.search.parse)").arg(siteName);

	QScriptEngine engine;
	QString errorDetail;
	if (!buildHelperEngine(repoRoot, &engine, &errorDetail)) {
		r.pass = false;
		r.detail = "helper engine setup failed: " + errorDetail;
		return r;
	}

	QFile modelFile(repoRoot + modelRelPath);
	if (!modelFile.open(QIODevice::ReadOnly)) {
		r.pass = false;
		r.detail = "could not read " + modelRelPath;
		return r;
	}
	const QString wrapped = wrapModelSource(modelFile.readAll());
	modelFile.close();

	QScriptValue source = engine.evaluate(wrapped, repoRoot + modelRelPath);
	if (engine.hasUncaughtException() || source.isError()) {
		r.pass = false;
		r.detail = "model eval exception: " + describeException(engine, source);
		return r;
	}

	QScriptValue parseFn = source.property("apis").property("json").property("search").property("parse");
	if (!parseFn.isFunction()) {
		r.pass = false;
		r.detail = "source.apis.json.search.parse is not a function";
		return r;
	}

	QString fixture;
	if (!readFile(repoRoot + fixtureRelPath, &fixture)) {
		r.pass = false;
		r.detail = "could not read " + fixtureRelPath;
		return r;
	}

	QScriptValueList args;
	args << QScriptValue(fixture);
	QScriptValue result = parseFn.call(QScriptValue(), args);
	if (engine.hasUncaughtException() || result.isError()) {
		r.pass = false;
		r.detail = "parse() exception: " + describeException(engine, result);
		return r;
	}

	if (result.property("error").isValid() && !result.property("error").isUndefined()) {
		r.pass = false;
		r.detail = "parse() returned an IError: " + result.property("error").toString();
		return r;
	}

	QScriptValue images = result.property("images");
	const int length = images.property("length").toInt32();
	r.pass = images.isArray() && length > 0;
	r.detail = QString("images.length=%1").arg(length);
	return r;
}


int main(int argc, char **argv)
{
	QCoreApplication app(argc, argv);

	QString repoRoot = QDir::currentPath();
	if (argc > 1) {
		repoRoot = QString::fromLocal8Bit(argv[1]);
	}
	repoRoot = QDir(repoRoot).absolutePath();

	out << "WP0.2 QtScript spike -- repo root: " << repoRoot << "\n";
	out << "-------------------------------------------------------------\n";

	QVector<CheckResult> results;
	results.append(check1_jsonRoundTrip(repoRoot));
	results.append(check2_es5Features());
	results.append(check3_dateParse());
	results.append(check4_exceptionLineNumber());
	results.append(check5_useStrict());
	results.append(check6_helperJsLoads(repoRoot));
	results.append(check7_modelEndToEnd(repoRoot, "Danbooru", "/src/sites/Danbooru/model.js", "/src/e2e/qt4-spike/fixtures/danbooru-posts.json"));
	results.append(check7_modelEndToEnd(repoRoot, "E621", "/src/sites/E621/model.js", "/src/e2e/qt4-spike/fixtures/e621-posts.json"));

	int failCount = 0;
	for (int i = 0; i < results.size(); ++i) {
		const CheckResult &r = results.at(i);
		out << (r.pass ? "PASS  " : "FAIL  ") << r.name << "\n";
		out << "      " << r.detail << "\n";
		if (!r.pass) {
			failCount++;
		}
	}

	out << "-------------------------------------------------------------\n";
	out << (results.size() - failCount) << "/" << results.size() << " checks passed.\n";
	out.flush();

	return failCount;
}
