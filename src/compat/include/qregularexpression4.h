#ifndef QT4COMPAT_QREGULAREXPRESSION4_H
#define QT4COMPAT_QREGULAREXPRESSION4_H

// Qt4 backport of QRegularExpression / QRegularExpressionMatch /
// QRegularExpressionMatchIterator, implemented over PCRE2 (16-bit code units,
// matching real QRegularExpression by construction: Qt 5/6's class is itself a
// PCRE2 wrapper). Offsets and lengths are UTF-16 code units, exactly like Qt's.
//
// Deliberate deviations, all unused by this codebase:
//  - MatchType partial-match modes are declared but only NormalMatch matches.
//  - No QStringView overloads (no QStringView in Qt4).
//  - No JIT (interpreter only, keeps every arch honest).

#include <QMetaType>
#include <QSharedData>
#include <QString>
#include <QStringList>
#include <QExplicitlySharedDataPointer>

class QRegularExpressionMatch;
class QRegularExpressionMatchIterator;
class QRegularExpressionPrivate;
class QRegularExpressionMatchPrivate;

class QRegularExpression
{
	public:
		enum PatternOption {
			NoPatternOption = 0x0000,
			CaseInsensitiveOption = 0x0001,
			DotMatchesEverythingOption = 0x0002,
			MultilineOption = 0x0004,
			ExtendedPatternSyntaxOption = 0x0008,
			InvertedGreedinessOption = 0x0010,
			DontCaptureOption = 0x0020,
			UseUnicodePropertiesOption = 0x0040
		};
		Q_DECLARE_FLAGS(PatternOptions, PatternOption)

		enum MatchType {
			NormalMatch = 0,
			PartialPreferCompleteMatch,
			PartialPreferFirstMatch,
			NoMatch
		};
		enum MatchOption {
			NoMatchOption = 0x0000,
			AnchoredMatchOption = 0x0001,        // Qt5 name
			AnchorAtOffsetMatchOption = 0x0001,  // Qt6 name
			DontCheckSubjectStringMatchOption = 0x0002
		};
		Q_DECLARE_FLAGS(MatchOptions, MatchOption)

		QRegularExpression();
		explicit QRegularExpression(const QString &pattern, PatternOptions options = NoPatternOption);
		QRegularExpression(const QRegularExpression &other);
		~QRegularExpression();
		QRegularExpression &operator=(const QRegularExpression &other);

		QString pattern() const;
		void setPattern(const QString &pattern);

		PatternOptions patternOptions() const;
		void setPatternOptions(PatternOptions options);

		bool isValid() const;
		QString errorString() const;
		int patternErrorOffset() const;

		int captureCount() const;
		QStringList namedCaptureGroups() const;

		QRegularExpressionMatch match(const QString &subject, int offset = 0,
			MatchType matchType = NormalMatch, MatchOptions matchOptions = NoMatchOption) const;
		QRegularExpressionMatchIterator globalMatch(const QString &subject, int offset = 0,
			MatchType matchType = NormalMatch, MatchOptions matchOptions = NoMatchOption) const;

		bool operator==(const QRegularExpression &other) const;
		bool operator!=(const QRegularExpression &other) const { return !operator==(other); }

		static QString escape(const QString &str);
		static QString anchoredPattern(const QString &expression);

		enum WildcardConversionOption {
			DefaultWildcardConversion = 0x0,
			UnanchoredWildcardConversion = 0x1,
			NonPathWildcardConversion = 0x2
		};
		Q_DECLARE_FLAGS(WildcardConversionOptions, WildcardConversionOption)

		static QString wildcardToRegularExpression(const QString &pattern,
			WildcardConversionOptions options = DefaultWildcardConversion);
		static QRegularExpression fromWildcard(const QString &pattern,
			Qt::CaseSensitivity cs = Qt::CaseInsensitive,
			WildcardConversionOptions options = DefaultWildcardConversion);

	private:
		friend class QRegularExpressionMatch;
		friend class QRegularExpressionMatchIterator;
		friend uint qHash(const QRegularExpression &key, uint seed);
		QExplicitlySharedDataPointer<QRegularExpressionPrivate> d;
};
Q_DECLARE_OPERATORS_FOR_FLAGS(QRegularExpression::PatternOptions)
Q_DECLARE_OPERATORS_FOR_FLAGS(QRegularExpression::MatchOptions)
Q_DECLARE_OPERATORS_FOR_FLAGS(QRegularExpression::WildcardConversionOptions)

uint qHash(const QRegularExpression &key, uint seed = 0);

class QRegularExpressionMatch
{
	public:
		QRegularExpressionMatch();
		QRegularExpressionMatch(const QRegularExpressionMatch &other);
		~QRegularExpressionMatch();
		QRegularExpressionMatch &operator=(const QRegularExpressionMatch &other);

		QRegularExpression regularExpression() const;
		QRegularExpression::MatchType matchType() const;
		QRegularExpression::MatchOptions matchOptions() const;

		bool isValid() const;
		bool hasMatch() const;
		bool hasPartialMatch() const;

		int lastCapturedIndex() const;

		QString captured(int nth = 0) const;
		QString captured(const QString &name) const;
		QStringList capturedTexts() const;

		int capturedStart(int nth = 0) const;
		int capturedEnd(int nth = 0) const;
		int capturedLength(int nth = 0) const;
		int capturedStart(const QString &name) const;
		int capturedEnd(const QString &name) const;
		int capturedLength(const QString &name) const;

	private:
		friend class QRegularExpression;
		friend class QRegularExpressionMatchIterator;
		explicit QRegularExpressionMatch(QRegularExpressionMatchPrivate *priv);
		QExplicitlySharedDataPointer<QRegularExpressionMatchPrivate> d;
};

class QRegularExpressionMatchIterator
{
	public:
		QRegularExpressionMatchIterator();
		QRegularExpressionMatchIterator(const QRegularExpressionMatchIterator &other);
		~QRegularExpressionMatchIterator();
		QRegularExpressionMatchIterator &operator=(const QRegularExpressionMatchIterator &other);

		bool isValid() const;
		bool hasNext() const;
		QRegularExpressionMatch next();
		QRegularExpressionMatch peekNext() const;

		QRegularExpression regularExpression() const;
		QRegularExpression::MatchType matchType() const;
		QRegularExpression::MatchOptions matchOptions() const;

	private:
		friend class QRegularExpression;
		QRegularExpressionMatchIterator(const QRegularExpression &re, const QString &subject,
			int offset, QRegularExpression::MatchType matchType, QRegularExpression::MatchOptions matchOptions);

		void findNext();

		QRegularExpression m_re;
		QString m_subject;
		QRegularExpression::MatchType m_matchType;
		QRegularExpression::MatchOptions m_matchOptions;
		QRegularExpressionMatch m_next;
		bool m_hasNext;
};

Q_DECLARE_METATYPE(QRegularExpression)

#endif // QT4COMPAT_QREGULAREXPRESSION4_H
