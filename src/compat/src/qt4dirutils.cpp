#include "qt4dirutils.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

bool q4RemoveDirRecursively(const QDir &dir)
{
	bool ok = true;
	const QFileInfoList entries = dir.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
	for (int i = 0; i < entries.count(); ++i) {
		const QFileInfo &info = entries.at(i);
		if (info.isDir() && !info.isSymLink()) {
			ok = q4RemoveDirRecursively(QDir(info.absoluteFilePath())) && ok;
		} else {
			ok = QFile::remove(info.absoluteFilePath()) && ok;
		}
	}
	return QDir().rmdir(dir.absolutePath()) && ok;
}
