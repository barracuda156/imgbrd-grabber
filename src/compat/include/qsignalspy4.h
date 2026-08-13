#ifndef QT4COMPAT_QSIGNALSPY_H
#define QT4COMPAT_QSIGNALSPY_H

// Qt4 backport of QSignalSpy::wait() (Qt 5.0), the sole addition every call
// site in this codebase needs. Qt4's own QSignalSpy (QtTest, header-only, no
// Q_OBJECT - the rename trick below is safe) is otherwise used as-is via
// inheritance; the constructor is inherited unchanged (every call site here
// uses the SIGNAL() string form Qt4 already supports).
//
// wait() polls the spy's own count() (inherited QList<QList<QVariant>>)
// rather than reconnecting to the spied signal, so it needs no access to
// QSignalSpy's private members.

#define QSignalSpy QT4COMPAT_QSignalSpyBase
#include <QtTest/qsignalspy.h>
#undef QSignalSpy

class QSignalSpy : public QT4COMPAT_QSignalSpyBase
{
	public:
		using QT4COMPAT_QSignalSpyBase::QT4COMPAT_QSignalSpyBase;

		bool wait(int timeout = 5000);
};

#endif // QT4COMPAT_QSIGNALSPY_H
