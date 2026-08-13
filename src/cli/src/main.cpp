#include <QCoreApplication>
#include <QMap>
#include <QScopedPointer>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QTextCodec>
#include "cli.h"
#include "functions.h"
#include "logger.h"
#include "metatypes.h"
#include "models/profile.h"
#include "network/ssl-certificates.h"


int main(int argc, char *argv[])
{
	QCoreApplication app(argc, argv);

	installBundledCaCertificates();

	// Qt4 doesn't recognize locales like "C.UTF-8" and silently falls back to
	// a "System" placeholder codec that drops non-ASCII bytes at every
	// QString<->char* boundary (toLocal8Bit/fromLocal8Bit, QFile filenames,
	// argv, ...); separately, QString's implicit const char* constructor
	// (every non-ASCII string literal in this codebase, e.g. site names)
	// uses a DIFFERENT codec setting and silently double-encodes UTF-8
	// source bytes as Latin-1 unless told otherwise. Qt5+ made UTF-8 the
	// universal default for both and these calls unnecessary, but Qt4 still
	// needs them explicitly. Confirmed via minimal repros against real Qt
	// 4.8.7 (WP3.4).
	QTextCodec::setCodecForLocale(QTextCodec::codecForName("UTF-8"));
	QTextCodec::setCodecForCStrings(QTextCodec::codecForName("UTF-8"));

	app.setApplicationName("Grabber");
	app.setApplicationVersion(VERSION);
	app.setOrganizationName("Bionus");
	app.setOrganizationDomain("bionus.fr.cr");
	QSettings::setDefaultFormat(QSettings::IniFormat);

	Logger::getInstance().initialize();

	registerMetaTypes();

	Profile profile(savePath());
	profile.purgeTemp(24 * 60 * 60);

	QMap<QString, QString> params;
	QStringList positionalArgs;
	return parseAndRunCliArgs(&app, &profile, false, params, positionalArgs);
}
