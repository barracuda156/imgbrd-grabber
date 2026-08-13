#ifndef QT4COMPAT_QSCREEN_H
#define QT4COMPAT_QSCREEN_H

// Qt4 backport of QScreen (Qt 5.0), size() only (the sole member this
// codebase uses, via GAnalytics's screen-resolution report). Backed by
// QApplication::desktop() - Qt4 has no per-QScreen object model, just the
// single QDesktopWidget the app already owns.
//
// Shares its header name with Qt4's own <QScreen> (qscreen_qws.h, QWS
// framebuffer internals - unrelated and unused by this codebase, since we
// never build the QWS platform). compat/include is searched (-I) before the
// Qt4 module dirs (-isystem), so this shim wins the #include <QScreen>
// lookup; Qt4's own QScreen remains reachable as <qscreen_qws.h> directly if
// ever needed.

#include <QSize>

class QScreen
{
	public:
		QSize size() const;
};

#endif // QT4COMPAT_QSCREEN_H
