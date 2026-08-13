#ifdef HEADLESS
	#include <QCoreApplication>
#else
	#include <QApplication>
#endif
#include <QTextCodec>
#include "functions.h"
#include "metatypes.h"
#include "vendor/catch/src/catch2/catch_all.hpp"


int main(int argc, char* argv[])
{
	#ifdef HEADLESS
		QCoreApplication app(argc, argv);
	#else
		QApplication app(argc, argv);
	#endif

	// Qt4 doesn't recognize locales like "C.UTF-8" and silently falls back to
	// a "System" placeholder codec that drops non-ASCII bytes at every
	// QString<->char* boundary (toLocal8Bit/fromLocal8Bit, QFile filenames,
	// ...); separately, QString's implicit const char* constructor (every
	// non-ASCII string literal in this codebase, e.g. site names) uses a
	// DIFFERENT codec setting and silently double-encodes UTF-8 source bytes
	// as Latin-1 unless told otherwise. Qt5+ made UTF-8 the universal default
	// for both and these calls unnecessary, but Qt4 still needs them
	// explicitly. Confirmed via minimal repros against real Qt 4.8.7 (WP3.4).
	QTextCodec::setCodecForLocale(QTextCodec::codecForName("UTF-8"));
	QTextCodec::setCodecForCStrings(QTextCodec::codecForName("UTF-8"));

	// Qt4's string-based Qt::QueuedConnection looks argument types up by name
	// at connect time (Qt5+ PMF connect() did this automatically); without
	// this, cross-thread signals carrying these types silently fail
	// ("Don't know how to handle ..."). cli's main() already calls this;
	// this binary never did (WP3.4).
	registerMetaTypes();

	// Used for networking and finding test resource files
	setTestModeEnabled(true);

	return Catch::Session().run(argc, argv);
}
