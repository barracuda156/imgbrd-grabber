#ifndef TAGS_DOCK_H
#define TAGS_DOCK_H

#include "dock.h"


namespace Ui
{
	class TagsDock;
}


class Profile;
class QEvent;
class QWidget;
class SearchTab;

class TagsDock : public Dock
{
	Q_OBJECT

	public:
		explicit TagsDock(Profile *profile, QWidget *parent);
		~TagsDock() override;

	protected:
		void changeEvent(QEvent *event) override;

	public slots:
		void tabChanged(SearchTab *tab) override;

	protected slots:
		void refresh();
		void linkHovered(const QString &tag);
		void contextMenu();
		void emitOpenInNewTab();

	signals:
		void open(const QString &tag);
		void openInNewTab(const QString &tag);

	private:
		Ui::TagsDock *ui;
		Profile *m_profile;
		// Qt4 has no QMetaObject::Connection (its connect() just returns
		// bool); track the currently-connected tab directly so it can be
		// disconnected by (sender, signal, receiver, slot) instead.
		SearchTab *m_connectedTab = nullptr;
		QString m_link;

};

#endif // TAGS_DOCK_H
