#include "qscreen4.h"

#include <QApplication>
#include <QDesktopWidget>

QSize QScreen::size() const
{
	return QApplication::desktop()->screenGeometry().size();
}
