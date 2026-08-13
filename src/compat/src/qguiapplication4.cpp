#include "qguiapplication4.h"

QScreen *QGuiApplication::primaryScreen()
{
	static QScreen screen;
	return QApplication::desktop() ? &screen : nullptr;
}
