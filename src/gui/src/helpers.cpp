#include "helpers.h"
#include <QBoxLayout>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGuiApplication>
#include <QLabel>
#include <QLayout>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QStyleFactory>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>
#if defined(Q_OS_WIN)
	#include <comdef.h>
	#include <QDir>
	#include <ShlObj.h>
	#include <Windows.h>
	#include "logger.h"
#elif defined(Q_OS_MAC)
	#include <QProcess>
	#include <QStringList>
#else
	#include <QDesktopServices>
	#include <QUrl>
#endif
#include <QSettings>
#include <QShortcut>
#include <QWidget>
#include "functions.h"


/**
 * Popup a message notifying the user that something went wrong.
 * @param	parent	The parent widget
 * @param	error	The error message
 */
void error(QWidget *parent, const QString &error)
{
	QMessageBox::critical(parent, QObject::tr("Error"), error);
}

/**
 * Opens the file explorer and select the file.
 * @param	pathIn	The path to the file.
 */
void showInGraphicalShell(const QString &pathIn)
{
	// Mac & Windows support folder or file.
	#if defined(Q_OS_WIN)
		QString path = QDir::toNativeSeparators(pathIn).toStdString().c_str();
		auto *filename = new wchar_t[path.length() + 1];
		path.toWCharArray(filename);
		filename[path.length()] = 0;
		ITEMIDLIST *pidl = nullptr;
		SFGAOF out;
		HRESULT hr = SHParseDisplayName(filename, nullptr, &pidl, SFGAO_FILESYSTEM, &out);
		if (SUCCEEDED(hr)) {
			SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
			ILFree(pidl);
		} else {
			log(QString("Error parsing path display name for '%1'").arg(pathIn), Logger::Error);
		}
	#elif defined(Q_OS_MAC) && !defined(QT_NO_PROCESS)
		QStringList scriptArgs;
		scriptArgs << QLatin1String("-e") << QString::fromLatin1("tell application \"Finder\" to reveal POSIX file \"%1\"").arg(pathIn);
		QProcess::execute(QLatin1String("/usr/bin/osascript"), scriptArgs);
		scriptArgs.clear();
		scriptArgs << QLatin1String("-e") << QLatin1String("tell application \"Finder\" to activate");
		QProcess::execute("/usr/bin/osascript", scriptArgs);
	#else
		QDesktopServices::openUrl(QUrl("file:///" + pathIn));
	#endif
}

void clearLayout(QLayout *layout)
{
	if (layout == nullptr) {
		return;
	}

	while (layout->count() > 0) {
		QLayoutItem *item = layout->takeAt(0);
		if (item->layout() != nullptr) {
			clearLayout(item->layout());
			item->layout()->deleteLater();
		}
		if (item->widget() != nullptr) {
			item->widget()->deleteLater();
		}
		delete item;
	}
}

void setupDialogShortcuts(QDialog *dialog, QSettings *settings)
{
	auto *accept = new QShortcut(getKeySequence(settings, "keyAcceptDialog", Qt::CTRL | Qt::Key_Y), dialog);
	QObject::connect(accept, SIGNAL(activated()), dialog, SLOT(accept()));

	auto *reject = new QShortcut(getKeySequence(settings, "keyDeclineDialog", Qt::CTRL | Qt::Key_N), dialog);
	QObject::connect(reject, SIGNAL(activated()), dialog, SLOT(reject()));
}


QString baseStyle(const QSettings *settings)
{
	const QStringList baseStyles = QStyleFactory::keys();
	QString defaultStyle = !baseStyles.isEmpty() ? (baseStyles.contains("windowsvista") ? "windowsvista" : baseStyles.first()) : "";
	#if defined(Q_OS_MAC) && (QT_VERSION < QT_VERSION_CHECK(5, 0, 0))
		// Qt4's QStyleFactory lists "Windows" first and the native style
		// ("Macintosh (aqua)") last, so falling back to first() loses the
		// platform look; Qt5+ lists the platform style first.
		for (const QString &style : baseStyles) {
			if (style.contains(QLatin1String("aqua"), Qt::CaseInsensitive)) {
				defaultStyle = style;
				break;
			}
		}
	#endif
	return settings->value("baseStyle", defaultStyle).toString();
}

bool isDarkTheme(const QSettings *settings)
{
	// Qt4 has no system color-scheme query; assume light (a native dark-mode
	// probe via AppleInterfaceStyle could slot in here later)
	const bool isDarkColorScheme = false;
	const bool supportsDarkTheme = baseStyle(settings) != QStringLiteral("windowsvista");
	return supportsDarkTheme && isDarkColorScheme;
}

void q4SetCurrentText(QComboBox *combo, const QString &text)
{
	const int i = combo->findText(text);
	if (i != -1) {
		combo->setCurrentIndex(i);
	} else if (combo->isEditable()) {
		combo->setEditText(text);
	} else {
		combo->setItemText(combo->currentIndex(), text);
	}
}

QVariant q4CurrentData(const QComboBox *combo)
{
	return combo->itemData(combo->currentIndex());
}

QTabBar *q4TabBar(QTabWidget *tabWidget)
{
	return tabWidget->findChild<QTabBar *>();
}

QString q4GetMultiLineText(QWidget *parent, const QString &title, const QString &label)
{
	QDialog dialog(parent);
	dialog.setWindowTitle(title);

	auto *layout = new QVBoxLayout(&dialog);
	layout->addWidget(new QLabel(label, &dialog));

	auto *textEdit = new QPlainTextEdit(&dialog);
	layout->addWidget(textEdit);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dialog);
	QObject::connect(buttons, SIGNAL(accepted()), &dialog, SLOT(accept()));
	QObject::connect(buttons, SIGNAL(rejected()), &dialog, SLOT(reject()));
	layout->addWidget(buttons);

	if (dialog.exec() != QDialog::Accepted) {
		return QString();
	}
	return textEdit->toPlainText();
}

namespace
{
	class Q4BoxLayoutAccess : public QBoxLayout
	{
		public:
			using QBoxLayout::insertItem;
	};
}

void q4InsertLayoutItem(QBoxLayout *layout, int index, QLayoutItem *item)
{
	static_cast<Q4BoxLayoutAccess *>(layout)->insertItem(index, item);
}

qreal q4DevicePixelRatio()
{
	return 1.0;
}
