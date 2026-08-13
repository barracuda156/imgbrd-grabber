#ifndef QT4COMPAT_QGUIAPPLICATION_H
#define QT4COMPAT_QGUIAPPLICATION_H

// Qt4 has no QGuiApplication/QApplication split (that's Qt5). Subclassing
// rather than a plain typedef so we have somewhere to hang the one Qt5+
// static this codebase calls (GAnalytics's screen-resolution report);
// nothing constructs a QGuiApplication instance directly, so the extra
// static is the only observable difference from the old bare alias.

#include <QApplication>
#include "QScreen"

class QGuiApplication : public QApplication
{
	public:
		using QApplication::QApplication;

		static QScreen *primaryScreen();
};

#endif // QT4COMPAT_QGUIAPPLICATION_H
