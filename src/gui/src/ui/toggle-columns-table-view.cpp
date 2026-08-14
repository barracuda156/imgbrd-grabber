#include "ui/toggle-columns-table-view.h"
#include <QHeaderView>
#include <QMenu>
#include <QSettings>
#include <QSortFilterProxyModel>
#include "functor-slot.h"


ToggleColumnsTableView::ToggleColumnsTableView(QWidget *parent)
	: QTableView(parent)
{
	horizontalHeader()->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(horizontalHeader(), SIGNAL(customContextMenuRequested(QPoint)), this, SLOT(headersContextMenu(QPoint)));

	// QHeaderView::setSectionsMovable (Qt 5.0); Qt4's name is setMovable().
	horizontalHeader()->setMovable(true);
}


void ToggleColumnsTableView::saveGeometry(QSettings *settings, const QString &group)
{
	settings->beginGroup(group);
	settings->setValue("headerState", horizontalHeader()->saveState());
	settings->endGroup();
}

void ToggleColumnsTableView::loadGeometry(QSettings *settings, const QString &group, const QList<int> &defaultColumns)
{
	settings->beginGroup(group);

	const auto state = settings->value("headerState").toByteArray();
	if (!state.isEmpty()) {
		horizontalHeader()->restoreState(state);
	} else {
		for (int i = 0; i < model()->columnCount(); ++i) {
			if (!defaultColumns.isEmpty() && !defaultColumns.contains(i)) {
				horizontalHeader()->setSectionHidden(i, true);
			}
		}
	}

	settings->endGroup();
}


void ToggleColumnsTableView::headersContextMenu(const QPoint &pos)
{
	Q_UNUSED(pos)

	auto *menu = new QMenu(this);

	const bool isSortable = dynamic_cast<QSortFilterProxyModel*>(model()) != nullptr;
	if (isSortable) {
		// Qt4 has no QMenu::addAction(text, functor) overload (Qt 5.6);
		// route through the project's functor-slot adapter instead.
		connectFunctor(menu->addAction(tr("Reset sorting")), SIGNAL(triggered()), this, [this]() { this->resetSort(); });
		menu->addSeparator();
	}

	for (int i = 0; i < model()->columnCount(); ++i) {
		const bool enabled = !horizontalHeader()->isSectionHidden(i);
		const QString title = model()->headerData(i, Qt::Horizontal, Qt::DisplayRole).toString();

		if (title.isEmpty()) {
			continue;
		}

		auto *action = menu->addAction(title);
		connectFunctor(action, SIGNAL(triggered()), this, [this, i]() { toggleColumn(i); });
		action->setCheckable(true);
		action->setChecked(enabled);
	}

	menu->exec(QCursor::pos());
}

void ToggleColumnsTableView::toggleColumn(int index)
{
	const bool current = horizontalHeader()->isSectionHidden(index);
	horizontalHeader()->setSectionHidden(index, !current);
}

void ToggleColumnsTableView::resetSort()
{
	auto *header = horizontalHeader();
	header->blockSignals(true);
	header->setSortIndicator (0, Qt::DescendingOrder);
	model()->sort(-1);
	header->blockSignals(false);
}
