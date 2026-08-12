#include "qoperatingsystemversion4.h"
#include <QtGlobal>
#ifdef Q_OS_UNIX
	#include <stdlib.h>
	#include <sys/utsname.h>
#endif


QOperatingSystemVersion::QOperatingSystemVersion(OSType type, int major, int minor, int micro)
	: m_type(type), m_major(major), m_minor(minor), m_micro(micro)
{}

QOperatingSystemVersion QOperatingSystemVersion::current()
{
	#ifdef Q_OS_MAC
		struct utsname u;
		if (uname(&u) == 0) {
			const int darwinMajor = atoi(u.release);
			if (darwinMajor >= 4) {
				return QOperatingSystemVersion(MacOS, 10, darwinMajor - 4, 0);
			}
		}
		return QOperatingSystemVersion(MacOS, -1, -1, -1);
	#else
		return QOperatingSystemVersion(Unknown, -1, -1, -1);
	#endif
}

QString QOperatingSystemVersion::name() const
{
	switch (m_type) {
		case Windows: return QString::fromLatin1("Windows");
		case MacOS: return QString::fromLatin1("macOS");
		case IOS: return QString::fromLatin1("iOS");
		case TvOS: return QString::fromLatin1("tvOS");
		case WatchOS: return QString::fromLatin1("watchOS");
		case Android: return QString::fromLatin1("Android");
		default: return QString();
	}
}

int QOperatingSystemVersion::segmentCount() const
{
	if (m_micro >= 0) {
		return 3;
	}
	if (m_minor >= 0) {
		return 2;
	}
	if (m_major >= 0) {
		return 1;
	}
	return 0;
}

bool QOperatingSystemVersion::isAnyOfType(std::initializer_list<OSType> types) const
{
	for (OSType type : types) {
		if (type == m_type) {
			return true;
		}
	}
	return false;
}
