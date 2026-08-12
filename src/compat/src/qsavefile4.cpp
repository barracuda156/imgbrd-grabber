#include "QSaveFile"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

#include <cstdio>

#ifdef Q_OS_UNIX
	#include <unistd.h>
#endif


QSaveFile::QSaveFile(const QString &name)
	: m_targetName(name), m_committed(false)
{
	// Temp file in the same directory so the final rename() stays on one
	// filesystem (atomic on POSIX)
	m_tempName = name + QLatin1String(".tmp.")
		+ QString::number(QCoreApplication::applicationPid());
}

QSaveFile::~QSaveFile()
{
	if (!m_committed) {
		if (isOpen()) {
			close();
		}
		if (QFile::exists(m_tempName)) {
			QFile::remove(m_tempName);
		}
	}
}

bool QSaveFile::open(OpenMode mode)
{
	setFileName(m_tempName);
	return QFile::open(mode);
}

bool QSaveFile::commit()
{
	if (!isOpen() || m_committed) {
		return false;
	}

	flush();
	#ifdef Q_OS_UNIX
		if (handle() != -1) {
			::fsync(handle());
		}
	#endif
	close();

	// std::rename replaces an existing target atomically on POSIX
	const QByteArray from = QFile::encodeName(m_tempName);
	const QByteArray to = QFile::encodeName(m_targetName);
	if (std::rename(from.constData(), to.constData()) != 0) {
		QFile::remove(m_tempName);
		return false;
	}

	m_committed = true;
	return true;
}

void QSaveFile::cancelWriting()
{
	if (isOpen()) {
		close();
	}
	QFile::remove(m_tempName);
}
