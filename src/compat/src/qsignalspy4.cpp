#include "qsignalspy4.h"

#include <QEventLoop>
#include <QTimer>

bool QSignalSpy::wait(int timeout)
{
	const int originalCount = count();

	QEventLoop loop;
	QTimer deadline;
	deadline.setSingleShot(true);
	QObject::connect(&deadline, SIGNAL(timeout()), &loop, SLOT(quit()));
	QTimer poll;
	QObject::connect(&poll, SIGNAL(timeout()), &loop, SLOT(quit()));

	deadline.start(timeout);
	poll.start(20);
	while (count() == originalCount && deadline.isActive()) {
		loop.exec();
	}

	return count() > originalCount;
}
