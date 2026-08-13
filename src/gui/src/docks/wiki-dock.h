#ifndef WIKI_DOCK_H
#define WIKI_DOCK_H

#include "dock.h"


namespace Ui
{
	class WikiDock;
}


class QEvent;
class QWidget;
class SearchTab;

class WikiDock : public Dock
{
	Q_OBJECT

	public:
		explicit WikiDock(QWidget *parent);
		~WikiDock() override;

	protected:
		void changeEvent(QEvent *event) override;

	public slots:
		void tabChanged(SearchTab *tab) override;

	protected slots:
		void refresh();

	signals:
		void open(const QString &tag);

	private:
		Ui::WikiDock *ui;
		// Qt4 has no QMetaObject::Connection (its connect() just returns
		// bool); track the currently-connected tab directly so it can be
		// disconnected by (sender, signal, receiver, slot) instead.
		SearchTab *m_connectedTab = nullptr;

};

#endif // WIKI_DOCK_H
