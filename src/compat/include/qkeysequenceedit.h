#ifndef QT4COMPAT_QKEYSEQUENCEEDIT_H
#define QT4COMPAT_QKEYSEQUENCEEDIT_H

// Qt4 replacement for QKeySequenceEdit (Qt 5.2). uic4 turns the 29 unknown
// <widget class="QKeySequenceEdit"> entries in options-window.ui into
// '#include <qkeysequenceedit.h>' + plain 'new QKeySequenceEdit(parent)', so
// providing this header on the include path makes the forms build with zero
// .ui edits. API surface matches what the generated code and
// options-window.cpp use: keySequence()/setKeySequence()/clear() +
// keySequenceChanged/editingFinished signals.

#include <QKeySequence>
#include <QLineEdit>

class QKeySequenceEdit : public QLineEdit
{
	Q_OBJECT
	Q_PROPERTY(QKeySequence keySequence READ keySequence WRITE setKeySequence NOTIFY keySequenceChanged USER true)

	public:
		explicit QKeySequenceEdit(QWidget *parent = nullptr);
		explicit QKeySequenceEdit(const QKeySequence &keySequence, QWidget *parent = nullptr);

		QKeySequence keySequence() const;

	public slots:
		void setKeySequence(const QKeySequence &keySequence);
		void clear();

	signals:
		void keySequenceChanged(const QKeySequence &keySequence);

	protected:
		void keyPressEvent(QKeyEvent *event) override;
		bool event(QEvent *event) override;

	private:
		QKeySequence m_keySequence;
};

#endif // QT4COMPAT_QKEYSEQUENCEEDIT_H
