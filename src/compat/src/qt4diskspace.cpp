#include "qt4compat.h"

#include <QFile>

#include <sys/statvfs.h>

qint64 q4BytesAvailable(const QString &dirPath)
{
	struct statvfs st;
	if (statvfs(QFile::encodeName(dirPath).constData(), &st) != 0) {
		return -1;
	}
	return static_cast<qint64>(st.f_bavail) * static_cast<qint64>(st.f_frsize);
}
