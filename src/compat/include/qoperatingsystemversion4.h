#ifndef QT4COMPAT_QOPERATINGSYSTEMVERSION_H
#define QT4COMPAT_QOPERATINGSYSTEMVERSION_H

// Qt4 backport of QOperatingSystemVersion (Qt 5.9), the subset used by the
// vendored qt-google-analytics (current(), type()/name(), version segments,
// segmentCount(), isAnyOfType()). Detection: uname() on Mac - Darwin kernel
// major N maps exactly to Mac OS X 10.(N-4) across the whole 10.6-10.15
// target range; everywhere else reports Unknown with zero segments. The only
// consumer builds analytics user-agent strings, so imprecision is harmless.

#include <initializer_list>
#include <QString>

class QOperatingSystemVersion
{
	public:
		enum OSType {
			Unknown = 0,
			Windows,
			MacOS,
			IOS,
			TvOS,
			WatchOS,
			Android
		};

		static QOperatingSystemVersion current();

		OSType type() const { return m_type; }
		QString name() const;
		int majorVersion() const { return m_major; }
		int minorVersion() const { return m_minor; }
		int microVersion() const { return m_micro; }
		int segmentCount() const;
		bool isAnyOfType(std::initializer_list<OSType> types) const;

	private:
		QOperatingSystemVersion(OSType type, int major, int minor, int micro);

		OSType m_type;
		int m_major;
		int m_minor;
		int m_micro;
};

#endif // QT4COMPAT_QOPERATINGSYSTEMVERSION_H
