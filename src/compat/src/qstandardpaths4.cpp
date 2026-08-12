#include "QStandardPaths"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>


QString QStandardPaths::writableLocation(StandardLocation type)
{
	switch (type) {
		case DesktopLocation:
			return QDesktopServices::storageLocation(QDesktopServices::DesktopLocation);
		case DocumentsLocation:
			return QDesktopServices::storageLocation(QDesktopServices::DocumentsLocation);
		case FontsLocation:
			return QDesktopServices::storageLocation(QDesktopServices::FontsLocation);
		case ApplicationsLocation:
			return QDesktopServices::storageLocation(QDesktopServices::ApplicationsLocation);
		case MusicLocation:
			return QDesktopServices::storageLocation(QDesktopServices::MusicLocation);
		case MoviesLocation:
			return QDesktopServices::storageLocation(QDesktopServices::MoviesLocation);
		case PicturesLocation:
		case DownloadLocation:
			return QDesktopServices::storageLocation(QDesktopServices::PicturesLocation);
		case TempLocation:
			return QDir::tempPath();
		case HomeLocation:
			return QDir::homePath();
		case DataLocation:
		case AppDataLocation:
		case GenericDataLocation:
			return QDesktopServices::storageLocation(QDesktopServices::DataLocation);
		case CacheLocation:
		case GenericCacheLocation:
			return QDesktopServices::storageLocation(QDesktopServices::CacheLocation);
		case RuntimeLocation:
			// No XDG runtime dir concept on Qt4/macOS; callers fall back to
			// TempLocation when this is empty (profile.cpp does exactly that)
			return QString();
		case ConfigLocation:
		case GenericConfigLocation:
			#ifdef Q_OS_MAC
				return QDir::homePath() + QLatin1String("/Library/Preferences");
			#else
				return QDir::homePath() + QLatin1String("/.config");
			#endif
		case AppConfigLocation:
			#ifdef Q_OS_MAC
				return QDir::homePath() + QLatin1String("/Library/Preferences/") + QCoreApplication::applicationName();
			#else
				return QDir::homePath() + QLatin1String("/.config/")
					+ QCoreApplication::organizationName() + QLatin1Char('/')
					+ QCoreApplication::applicationName();
			#endif
	}
	return QString();
}
