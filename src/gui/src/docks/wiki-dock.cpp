#include "docks/wiki-dock.h"
#include <QEvent>
#include <ui_wiki-dock.h>
#include "tabs/search-tab.h"


WikiDock::WikiDock(QWidget *parent)
	: Dock(parent), ui(new Ui::WikiDock)
{
	ui->setupUi(this);

	connect(ui->labelWiki, SIGNAL(linkActivated(QString)), this, SIGNAL(open(QString)));
}

WikiDock::~WikiDock()
{
	close();
	delete ui;
}

void WikiDock::changeEvent(QEvent *event)
{
	if (event->type() == QEvent::LanguageChange) {
		ui->retranslateUi(this);
	}

	QWidget::changeEvent(event);
}

void WikiDock::tabChanged(SearchTab *tab)
{
	Dock::tabChanged(tab);

	// Only keep the last active tab connected
	if (m_connectedTab != nullptr) {
		disconnect(m_connectedTab, SIGNAL(wikiChanged()), this, SLOT(refresh()));
	}
	m_connectedTab = tab;
	connect(tab, SIGNAL(wikiChanged()), this, SLOT(refresh()));

	refresh();
}

void WikiDock::refresh()
{
	static const QString style = "<style>.title { font-weight: bold; } ul { margin-left: -30px; }</style>";
	ui->labelWiki->setText(style + m_currentTab->wiki());
}
