#ifndef HELPERS_H
#define HELPERS_H

#include <QString>
#include <QVariant>


class QBoxLayout;
class QComboBox;
class QDialog;
class QLayout;
class QLayoutItem;
class QSettings;
class QTabBar;
class QTabWidget;
class QWidget;


void error(QWidget *parent, const QString &message);
void showInGraphicalShell(const QString &path);
void clearLayout(QLayout *layout);
void setupDialogShortcuts(QDialog *dialog, QSettings *settings);
// QComboBox::setCurrentText (Qt5). Qt4 only has it as a QT3_SUPPORT inline
// shim, which isn't reliably enabled (not in this MacPorts Qt 4.8.7 build) -
// same fallback logic Qt4's own qcombobox.h has under that guard.
void q4SetCurrentText(QComboBox *combo, const QString &text);
// QComboBox::currentData (Qt 5.2). Qt4 only has itemData(index).
QVariant q4CurrentData(const QComboBox *combo);
// QTabWidget::tabBar() was made public in Qt 5.4; Qt4's is protected.
// findChild() reaches it without needing access to the protected accessor.
QTabBar *q4TabBar(QTabWidget *tabWidget);
// QInputDialog::getMultiLineText (Qt 5.2). Qt4's QInputDialog predates
// multi-line input mode entirely, so this is a small standalone QDialog
// instead of a QInputDialog configuration. Same call shape as the Qt5
// static (minus the optional args this project doesn't use); returns an
// empty string on cancel, matching Qt5's ok==nullptr/no-initial-text case.
QString q4GetMultiLineText(QWidget *parent, const QString &title, const QString &label);
// QBoxLayout::insertItem() was made public in Qt 5/6; Qt4's is protected. A
// throwaway subclass that only relaxes access (adds no members) is safe to
// static_cast a QBoxLayout* through, same trick as SleeperThread/QThread.
void q4InsertLayoutItem(QBoxLayout *layout, int index, QLayoutItem *item);
// Qt4 has no HiDPI/device-pixel-ratio concept at all (added Qt 5.0); it
// always renders at 1x, so this is the correct stand-in, not a placeholder.
qreal q4DevicePixelRatio();

QString baseStyle(const QSettings *settings);
bool isDarkTheme(const QSettings *settings);

#endif // HELPERS_H
