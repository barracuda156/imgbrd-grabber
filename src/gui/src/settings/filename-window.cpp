#include "settings/filename-window.h"
#include <QDesktopServices>
#include <QMessageBox>
#include <QRegularExpression>
#include <ui_filename-window.h>
#include "filename/filename.h"
#include "models/image.h"
#include "models/profile.h"
#include "models/site.h"


FilenameWindow::FilenameWindow(Profile *profile, QString value, QWidget *parent)
	: QDialog(parent), ui(new Ui::FilenameWindow), m_profile(profile)
{
	ui->setupUi(this);

	#if defined(USE_QSCINTILLA)
		m_scintilla = new QsciScintilla(this);
		QsciLexerJavaScript *lexer = new QsciLexerJavaScript(this);
		m_scintilla->setLexer(lexer);
	#else
		m_scintilla = new QTextEdit(this);
	#endif

	connect(ui->radioJavascript, SIGNAL(toggled(bool)), m_scintilla, SLOT(setEnabled(bool)));
	ui->verticalLayout->insertWidget(ui->verticalLayout->count() - 1, m_scintilla);

	if (value.startsWith("javascript:")) {
		value = value.right(value.length() - 11);
		m_scintilla->setText(value);
		ui->lineClassic->setEnabled(false);
		ui->radioJavascript->toggle();
	} else {
		ui->lineClassic->setText(value);
		m_scintilla->setEnabled(false);
		ui->radioClassic->toggle();
	}

	connect(this, SIGNAL(accepted()), this, SLOT(send()));
}

FilenameWindow::~FilenameWindow()
{
	delete ui;
}

void FilenameWindow::validateClassicFilename(QString text)
{
	QString message;
	Filename fn(text);
	fn.isValid(m_profile, &message);
	ui->labelValidator->setText(message);

	text = text.replace("\\", "\\\\").replace("'", "\\'");

	static const QRegularExpression date("%date:format=([^%]+)%");
	int pos = 0;
	// QString::indexOf(QRegularExpression, int, QRegularExpressionMatch*)
	// (Qt 5.5) can't be shimmed onto QString; match directly via the regex
	// instead and advance pos by hand.
	QRegularExpressionMatch match = date.match(text, pos);
	while (match.hasMatch()) {
		pos = match.capturedStart();
		QString cap = match.captured(1);
		QString format;
		for (const QChar &c : cap) {
			if (c == 'Y') {
				format += "' + date.getFullYear() + '";
			} else if (c == 'M') {
				format += "' + date.getMonth() + '";
			} else if (c == 'd') {
				format += "' + date.getDate() + '";
			} else if (c == 'h') {
				format += "' + date.getHours() + '";
			} else if (c == 'm') {
				format += "' + date.getMinutes() + '";
			} else if (c == 's') {
				format += "' + date.getSeconds() + '";
			} else {
				format += c;
			}
		}

		text = text.left(pos) + format + text.mid(pos + match.capturedLength());
		pos += match.capturedLength();
		match = date.match(text, pos);
	}

	static const QRegularExpression rxVariable("%([^%]+)%");
	// QString::replace(const QRegularExpression &, ...) (Qt 5.0) can't be
	// shimmed onto QString either; replaceRegex() is the project's existing
	// free-function equivalent (see qregularexpression4.h).
	QString value = "'" + replaceRegex(text, rxVariable, "' + \\1 + '").remove(" + '' + ").trimmed() + "'";
	if (value.startsWith("' + ")) {
		value = value.right(value.length() - 4);
	}
	if (value.startsWith("'' + ")) {
		value = value.right(value.length() - 5);
	}
	if (value.endsWith(" + '")) {
		value = value.left(value.length() - 4);
	}
	if (value.endsWith(" + ''")) {
		value = value.left(value.length() - 5);
	}

	m_scintilla->setText(value);
}

void FilenameWindow::helpClassic()
{
	QDesktopServices::openUrl(QUrl(QString(PROJECT_WEBSITE_URL) + "/docs/filename.html"));
}
void FilenameWindow::helpJavascript()
{
	QDesktopServices::openUrl(QUrl(QString(PROJECT_WEBSITE_URL) + "/docs/filename.html#javascript"));
}

QString FilenameWindow::format() const
{
	if (ui->radioJavascript->isChecked()) {
		#if defined(USE_QSCINTILLA)
			return "javascript:" + m_scintilla->text();
		#else
			return "javascript:" + m_scintilla->toPlainText();
		#endif
	}

	return ui->lineClassic->text();
}

void FilenameWindow::done(int r)
{
	QMap<QString, Site*> sites = m_profile->getSites();

	if (QDialog::Accepted == r && ui->radioJavascript->isChecked() && !sites.isEmpty()) {
		// QMap::first() (Qt 5.10); Qt4's QMap only has iterator access.
		Site *site = *sites.constBegin();

		QMap<QString, QString> info;
		info.insert("tags_general", "general_1 general_2");
		info.insert("tags_artist", "artist_1 artist_2");
		info.insert("tags_model", "model_1 model_2");
		info.insert("tags_character", "character_1 character_2");
		info.insert("tags_copyright", "copyright_1 copyright_2");

		Image image(site, info, m_profile);
		QStringList det = image.paths(format(), QString(), 0);

		if (det.isEmpty()) {
			const int reply = QMessageBox::question(this, tr("Warning"), tr("You script contains error, are you sure you want to save it?"), QMessageBox::Yes | QMessageBox::Cancel);
			if (reply == QMessageBox::Cancel) {
				return;
			}
		}
	}

	QDialog::done(r);
}

void FilenameWindow::send()
{
	emit validated(format());
}
