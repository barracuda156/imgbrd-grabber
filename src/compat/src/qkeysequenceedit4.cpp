#include "qkeysequenceedit.h"

#include <QEvent>
#include <QKeyEvent>


QKeySequenceEdit::QKeySequenceEdit(QWidget *parent)
	: QLineEdit(parent)
{
	setReadOnly(false);
	setPlaceholderText(tr("Press shortcut"));
}

QKeySequenceEdit::QKeySequenceEdit(const QKeySequence &keySequence, QWidget *parent)
	: QLineEdit(parent)
{
	setPlaceholderText(tr("Press shortcut"));
	setKeySequence(keySequence);
}

QKeySequence QKeySequenceEdit::keySequence() const
{
	return m_keySequence;
}

void QKeySequenceEdit::setKeySequence(const QKeySequence &keySequence)
{
	if (m_keySequence == keySequence) {
		return;
	}
	m_keySequence = keySequence;
	setText(keySequence.toString(QKeySequence::NativeText));
	emit keySequenceChanged(keySequence);
}

void QKeySequenceEdit::clear()
{
	setKeySequence(QKeySequence());
	QLineEdit::clear();
}

void QKeySequenceEdit::keyPressEvent(QKeyEvent *event)
{
	const int key = event->key();

	// A bare modifier press is not a shortcut yet
	if (key == Qt::Key_Control || key == Qt::Key_Shift || key == Qt::Key_Alt
		|| key == Qt::Key_Meta || key == Qt::Key_AltGr || key == Qt::Key_unknown) {
		event->accept();
		return;
	}

	// Backspace/Delete with no modifier clears the shortcut
	if ((key == Qt::Key_Backspace || key == Qt::Key_Delete)
		&& (event->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier) {
		clear();
		event->accept();
		return;
	}

	setKeySequence(QKeySequence(int(event->modifiers() & ~Qt::KeypadModifier) | key));
	event->accept();
}

bool QKeySequenceEdit::event(QEvent *event)
{
	// Swallow shortcut resolution so Tab, Ctrl+A etc. reach keyPressEvent
	// instead of triggering application shortcuts while capturing
	if (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::Shortcut) {
		event->accept();
		return true;
	}
	return QLineEdit::event(event);
}
