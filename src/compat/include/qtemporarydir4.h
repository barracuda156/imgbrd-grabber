#ifndef QT4COMPAT_QTEMPORARYDIR_H
#define QT4COMPAT_QTEMPORARYDIR_H

// Qt4 backport of QTemporaryDir (Qt 5.0): mkdtemp()-backed unique directory,
// removed recursively on destruction unless setAutoRemove(false). Subset used
// by the codebase (backup.cpp, ffmpeg.cpp, source-importer.cpp) plus
// filePath() for completeness. POSIX-only, like every other target of this
// port (macOS + the Linux syntax-check host).

#include <QString>

class QTemporaryDir
{
	public:
		QTemporaryDir();
		explicit QTemporaryDir(const QString &templatePath);
		~QTemporaryDir();
		QTemporaryDir(const QTemporaryDir &) = delete;
		QTemporaryDir &operator=(const QTemporaryDir &) = delete;

		bool isValid() const;
		QString path() const;
		QString filePath(const QString &fileName) const;

		bool autoRemove() const;
		void setAutoRemove(bool autoRemove);
		bool remove();

	private:
		void create(const QString &templatePath);

		QString m_path;
		bool m_autoRemove;
};

#endif // QT4COMPAT_QTEMPORARYDIR_H
