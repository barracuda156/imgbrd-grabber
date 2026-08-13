#ifndef QT4COMPAT_QT4DIRUTILS_H
#define QT4COMPAT_QT4DIRUTILS_H

// Qt4 backport of QDir::removeRecursively (Qt 5.0). A free function, not a
// QDir member: <QDir> is pulled in by many other Qt4 headers too (QFileInfo
// returns QDir by value from dir()/absoluteDir()), so shimming the class
// itself the way the isolated single-purpose shims here do (QScreen,
// QSignalSpy - confirmed safe, nothing else in Qt4 returns/takes those types)
// risks corrupting THEIR view of QDir in the same translation unit - which is
// exactly what happened the first time this was tried (broke
// QFileInfo::dir()'s return type in md5-database.cpp). Used at the ~2 call
// sites that need it (raii-helpers.h, qtemporarydir4.cpp).

class QDir;

bool q4RemoveDirRecursively(const QDir &dir);

#endif // QT4COMPAT_QT4DIRUTILS_H
