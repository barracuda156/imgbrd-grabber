#ifndef SOURCE_IMPORTER_H
#define SOURCE_IMPORTER_H

#include <QObject>
#include <QNetworkAccessManager>


class Profile;
class QNetworkReply;
class Source;

class SourceImporter : public QObject
{
	Q_OBJECT

	public:
		enum ImportResult
		{
			NetworkError,
			ZipError,
			SourceError,
			Success,
		};

		explicit SourceImporter(Profile *profile, QObject *parent = nullptr);

	public slots:
		void load(const QUrl &url) const;

	protected slots:
		void finishedLoading(QNetworkReply *reply);
		Source *importSource(const QString &path);

	signals:
		// Qualified (even though ImportResult is already in scope here) so
		// this matches connect() call sites outside the class, the same
		// convention PageApi::LoadResult/TagApiBase::LoadResult already use -
		// old-style SIGNAL()/SLOT() macros match by exact normalized text,
		// and an unqualified vs. qualified spelling mismatch is a silent
		// runtime no-op, not a compile error.
		void finished(SourceImporter::ImportResult result, QList<Source*> sources);

	private:
		Profile *m_profile;
		QNetworkAccessManager *m_manager;
		mutable int m_redirects = 0; // load() is const; reset per load
};

#endif // SOURCE_IMPORTER_H
