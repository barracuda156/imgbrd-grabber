#ifndef HELPERS_H
#define HELPERS_H

#include <QString>
#include <QVariant>


class QComboBox;
class QDialog;
class QLayout;
class QSettings;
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

QString baseStyle(const QSettings *settings);
bool isDarkTheme(const QSettings *settings);

#endif // HELPERS_H
