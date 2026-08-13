#include "qtemporarydir4.h"
#include "qt4dirutils.h"
#include <stdlib.h> // mkdtemp is POSIX, not std C - not guaranteed via <cstdlib>
#include <unistd.h> // ...and on BSD/Darwin (unlike glibc) it's declared here, not stdlib.h
#include <QDir>
#include <QFile>


QTemporaryDir::QTemporaryDir()
	: m_autoRemove(true)
{
	create(QDir::tempPath() + QLatin1String("/qt_temp.XXXXXX"));
}

QTemporaryDir::QTemporaryDir(const QString &templatePath)
	: m_autoRemove(true)
{
	QString tpl = templatePath;
	if (!tpl.endsWith(QLatin1String("XXXXXX"))) {
		tpl += QLatin1String(".XXXXXX");
	}
	create(tpl);
}

QTemporaryDir::~QTemporaryDir()
{
	if (m_autoRemove) {
		remove();
	}
}

void QTemporaryDir::create(const QString &templatePath)
{
	QByteArray tpl = QFile::encodeName(templatePath);
	if (::mkdtemp(tpl.data()) != nullptr) {
		m_path = QFile::decodeName(tpl.constData());
	}
}

bool QTemporaryDir::isValid() const
{
	return !m_path.isEmpty();
}

QString QTemporaryDir::path() const
{
	return m_path;
}

QString QTemporaryDir::filePath(const QString &fileName) const
{
	if (m_path.isEmpty()) {
		return QString();
	}
	return m_path + QLatin1Char('/') + fileName;
}

bool QTemporaryDir::autoRemove() const
{
	return m_autoRemove;
}

void QTemporaryDir::setAutoRemove(bool autoRemove)
{
	m_autoRemove = autoRemove;
}

bool QTemporaryDir::remove()
{
	if (!isValid()) {
		return false;
	}
	return q4RemoveDirRecursively(QDir(m_path));
}
