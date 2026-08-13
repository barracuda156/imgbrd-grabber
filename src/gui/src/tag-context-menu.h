#ifndef TAG_CONTEXT_MENU_H
#define TAG_CONTEXT_MENU_H

#include <QList>
#include <QMenu>
#include <QString>
#include <QUrl>


class Profile;
class Site;
class Tag;

class TagContextMenu : public QMenu
{
	Q_OBJECT

	public:
		TagContextMenu(QString tag, QList<Tag> allTags, QUrl browserUrl, Profile *profile, QList<Site*> sites, bool setImage = false, QWidget *parent = nullptr);
		// Declared here but defined in the .cpp (where tags/tag.h is
		// included) rather than left implicit: Qt4's QList<T> needs T
		// complete for its destructor, and an implicit ~TagContextMenu()
		// gets instantiated wherever this header is included on its own -
		// e.g. moc_tag-context-menu.cxx - where Tag is still just
		// forward-declared.
		~TagContextMenu() override;

	protected slots:
		void favorite();
		void setfavorite();
		void unfavorite();
		void viewitlater();
		void unviewitlater();
		void ignore();
		void unignore();
		void remove();
		void unremove();
		void blacklist();
		void blacklistSite();
		void unblacklist();
		void unblacklistSite();
		void openInNewTab();
		void openInNewWindow();
		void openInBrowser();
		void copyTagToClipboard();
		void copyAllTagsToClipboard();
		void copyAllTagsWithNamespacesToClipboard();

	signals:
		void setFavoriteImage();
		void openNewTab(const QString & = QString());

	private:
		QString m_tag;
		QList<Tag> m_allTags;
		QUrl m_browserUrl;
		Profile *m_profile;
		QList<Site*> m_sites;
};

#endif // TAG_CONTEXT_MENU_H
