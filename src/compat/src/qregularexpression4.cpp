#include "qregularexpression4.h"

#define PCRE2_CODE_UNIT_WIDTH 16
#include <pcre2.h>

#include <QHash>
#include <QPair>
#include <QVector>


/*
 * Pattern side
 */

class QRegularExpressionPrivate : public QSharedData
{
	public:
		QRegularExpressionPrivate() = default;
		QRegularExpressionPrivate(const QRegularExpressionPrivate &other)
			: QSharedData(other), pattern(other.pattern), patternOptions(other.patternOptions)
		{ compile(); }
		~QRegularExpressionPrivate()
		{
			if (code != nullptr) {
				pcre2_code_free(code);
			}
		}

		void compile()
		{
			if (code != nullptr) {
				pcre2_code_free(code);
				code = nullptr;
			}
			errorCode = 0;
			errorOffset = -1;

			uint32_t options = PCRE2_UTF | PCRE2_UCP;
			#ifdef PCRE2_MATCH_INVALID_UTF
				options |= PCRE2_MATCH_INVALID_UTF;
			#endif
			if (patternOptions & QRegularExpression::CaseInsensitiveOption) {
				options |= PCRE2_CASELESS;
			}
			if (patternOptions & QRegularExpression::DotMatchesEverythingOption) {
				options |= PCRE2_DOTALL;
			}
			if (patternOptions & QRegularExpression::MultilineOption) {
				options |= PCRE2_MULTILINE;
			}
			if (patternOptions & QRegularExpression::ExtendedPatternSyntaxOption) {
				options |= PCRE2_EXTENDED;
			}
			if (patternOptions & QRegularExpression::InvertedGreedinessOption) {
				options |= PCRE2_UNGREEDY;
			}
			if (patternOptions & QRegularExpression::DontCaptureOption) {
				options |= PCRE2_NO_AUTO_CAPTURE;
			}

			int err = 0;
			PCRE2_SIZE errOffset = 0;
			code = pcre2_compile(
				reinterpret_cast<PCRE2_SPTR>(pattern.utf16()),
				pattern.length(),
				options,
				&err,
				&errOffset,
				nullptr
			);
			if (code == nullptr) {
				errorCode = err;
				errorOffset = static_cast<int>(errOffset);
			}
			// No pcre2_jit_compile() on purpose: interpreted matching everywhere
			// (identical behavior across ppc/i386/x86_64, no sljit questions).
		}

		QString pattern;
		QRegularExpression::PatternOptions patternOptions = QRegularExpression::NoPatternOption;
		pcre2_code *code = nullptr;
		int errorCode = 0;
		int errorOffset = -1;
};


/*
 * Match side
 */

class QRegularExpressionMatchPrivate : public QSharedData
{
	public:
		QRegularExpression re;
		QString subject;
		QRegularExpression::MatchType matchType = QRegularExpression::NoMatch;
		QRegularExpression::MatchOptions matchOptions = QRegularExpression::NoMatchOption;

		bool valid = false;
		bool hasMatch = false;
		int lastCapturedIndex = -1;
		// (start, end) offsets in UTF-16 code units per capture group, -1/-1 when
		// the group did not participate in the match
		QVector<QPair<int, int> > offsets;

		int indexForName(const QString &name) const
		{
			// Qt semantics: with duplicate names, the first (lowest-numbered) group
			// with that name that participated in the match wins; if none
			// participated, any group of that name yields the "absent" values.
			const QStringList names = re.namedCaptureGroups();
			int fallback = -1;
			for (int i = 0; i < names.count(); ++i) {
				if (names.at(i) == name) {
					if (fallback == -1) {
						fallback = i;
					}
					if (i < offsets.count() && offsets.at(i).first != -1) {
						return i;
					}
				}
			}
			return fallback;
		}
};


static QRegularExpressionMatchPrivate *doMatch(
	const QRegularExpression &re,
	pcre2_code *code,
	const QString &subject,
	int offset,
	QRegularExpression::MatchType matchType,
	QRegularExpression::MatchOptions matchOptions,
	uint32_t extraPcreOptions)
{
	auto *priv = new QRegularExpressionMatchPrivate;
	priv->re = re;
	priv->subject = subject;
	priv->matchType = matchType;
	priv->matchOptions = matchOptions;

	if (code == nullptr || matchType == QRegularExpression::NoMatch) {
		return priv;
	}
	priv->valid = true;

	if (offset < 0) {
		offset += subject.length();
	}
	if (offset < 0 || offset > subject.length()) {
		return priv;
	}

	uint32_t options = extraPcreOptions;
	if (matchOptions & QRegularExpression::AnchoredMatchOption) {
		options |= PCRE2_ANCHORED;
	}

	pcre2_match_data *matchData = pcre2_match_data_create_from_pattern(code, nullptr);
	const int rc = pcre2_match(
		code,
		reinterpret_cast<PCRE2_SPTR>(subject.utf16()),
		subject.length(),
		offset,
		options,
		matchData,
		nullptr
	);

	if (rc >= 0) {
		priv->hasMatch = true;

		uint32_t captureCount = 0;
		pcre2_pattern_info(code, PCRE2_INFO_CAPTURECOUNT, &captureCount);

		const PCRE2_SIZE *ovector = pcre2_get_ovector_pointer(matchData);
		const uint32_t ovCount = pcre2_get_ovector_count(matchData);
		priv->offsets.resize(captureCount + 1);
		for (uint32_t i = 0; i <= captureCount; ++i) {
			if (i < ovCount && ovector[2 * i] != PCRE2_UNSET) {
				priv->offsets[i] = qMakePair(static_cast<int>(ovector[2 * i]), static_cast<int>(ovector[2 * i + 1]));
			} else {
				priv->offsets[i] = qMakePair(-1, -1);
			}
		}
		// rc is the highest participating group + 1 (same value Qt exposes)
		priv->lastCapturedIndex = rc - 1;
	}

	pcre2_match_data_free(matchData);
	return priv;
}


/*
 * QRegularExpression
 */

QRegularExpression::QRegularExpression()
	: d(new QRegularExpressionPrivate)
{
	d->compile();
}

QRegularExpression::QRegularExpression(const QString &pattern, PatternOptions options)
	: d(new QRegularExpressionPrivate)
{
	d->pattern = pattern;
	d->patternOptions = options;
	d->compile();
}

QRegularExpression::QRegularExpression(const QRegularExpression &other) = default;
QRegularExpression::~QRegularExpression() = default;
QRegularExpression &QRegularExpression::operator=(const QRegularExpression &other) = default;

QString QRegularExpression::pattern() const
{ return d->pattern; }

void QRegularExpression::setPattern(const QString &pattern)
{
	d.detach();
	d->pattern = pattern;
	d->compile();
}

QRegularExpression::PatternOptions QRegularExpression::patternOptions() const
{ return d->patternOptions; }

void QRegularExpression::setPatternOptions(PatternOptions options)
{
	d.detach();
	d->patternOptions = options;
	d->compile();
}

bool QRegularExpression::isValid() const
{ return d->code != nullptr; }

QString QRegularExpression::errorString() const
{
	if (d->code != nullptr) {
		return QString::fromLatin1("no error");
	}
	PCRE2_UCHAR buf[256];
	const int len = pcre2_get_error_message(d->errorCode, buf, sizeof(buf) / sizeof(buf[0]));
	if (len < 0) {
		return QString::fromLatin1("unknown error");
	}
	return QString::fromUtf16(reinterpret_cast<const ushort *>(buf), len);
}

int QRegularExpression::patternErrorOffset() const
{ return d->errorOffset; }

int QRegularExpression::captureCount() const
{
	if (d->code == nullptr) {
		return -1;
	}
	uint32_t count = 0;
	pcre2_pattern_info(d->code, PCRE2_INFO_CAPTURECOUNT, &count);
	return static_cast<int>(count);
}

QStringList QRegularExpression::namedCaptureGroups() const
{
	if (d->code == nullptr) {
		return QStringList();
	}

	uint32_t captureCount = 0;
	pcre2_pattern_info(d->code, PCRE2_INFO_CAPTURECOUNT, &captureCount);

	// Index-ordered list, one entry per group starting at the implicit group 0,
	// empty strings for unnamed groups (the JS bridge zips this against indices).
	QStringList result;
	for (uint32_t i = 0; i <= captureCount; ++i) {
		result.append(QString());
	}

	uint32_t nameCount = 0;
	uint32_t nameEntrySize = 0;
	PCRE2_SPTR nameTable = nullptr;
	pcre2_pattern_info(d->code, PCRE2_INFO_NAMECOUNT, &nameCount);
	pcre2_pattern_info(d->code, PCRE2_INFO_NAMEENTRYSIZE, &nameEntrySize);
	pcre2_pattern_info(d->code, PCRE2_INFO_NAMETABLE, &nameTable);

	for (uint32_t i = 0; i < nameCount; ++i) {
		const PCRE2_SPTR entry = nameTable + i * nameEntrySize;
		const uint32_t groupIndex = entry[0];
		const ushort *name = reinterpret_cast<const ushort *>(entry + 1);
		int nameLen = 0;
		while (name[nameLen] != 0) {
			++nameLen;
		}
		if (groupIndex < static_cast<uint32_t>(result.count())) {
			result[groupIndex] = QString::fromUtf16(name, nameLen);
		}
	}

	return result;
}

QRegularExpressionMatch QRegularExpression::match(const QString &subject, int offset,
	MatchType matchType, MatchOptions matchOptions) const
{
	return QRegularExpressionMatch(doMatch(*this, d->code, subject, offset, matchType, matchOptions, 0));
}

QRegularExpressionMatchIterator QRegularExpression::globalMatch(const QString &subject, int offset,
	MatchType matchType, MatchOptions matchOptions) const
{
	return QRegularExpressionMatchIterator(*this, subject, offset, matchType, matchOptions);
}

bool QRegularExpression::operator==(const QRegularExpression &other) const
{
	return d == other.d || (d->pattern == other.d->pattern && d->patternOptions == other.d->patternOptions);
}

uint qHash(const QRegularExpression &key, uint seed)
{
	return qHash(key.d->pattern) ^ (uint(int(key.d->patternOptions)) + seed);
}

QString QRegularExpression::escape(const QString &str)
{
	QString result;
	result.reserve(str.length() * 2);

	for (int i = 0; i < str.length(); ++i) {
		const QChar current = str.at(i);
		if (current == QChar('\0')) {
			result.append(QLatin1Char('\\'));
			result.append(QLatin1Char('0'));
		} else if ((current < QLatin1Char('a') || current > QLatin1Char('z'))
			&& (current < QLatin1Char('A') || current > QLatin1Char('Z'))
			&& (current < QLatin1Char('0') || current > QLatin1Char('9'))
			&& current != QLatin1Char('_')) {
			result.append(QLatin1Char('\\'));
			result.append(current);
		} else {
			result.append(current);
		}
	}

	result.squeeze();
	return result;
}

QString QRegularExpression::anchoredPattern(const QString &expression)
{
	return QLatin1String("\\A(?:") + expression + QLatin1String(")\\z");
}

QString QRegularExpression::wildcardToRegularExpression(const QString &pattern, WildcardConversionOptions options)
{
	// Port of Qt 6's translation, including the default path-aware semantics
	// ('*'/'?' do not cross '/'), so behavior matches the Qt6 build bit-for-bit.
	const int wclen = pattern.length();
	QString rx;
	rx.reserve(wclen + wclen / 16);
	int i = 0;
	const QChar *wc = pattern.unicode();

	const bool nonPath = (options & NonPathWildcardConversion);
	const QLatin1String starEscape(nonPath ? ".*" : "[^/]*");
	const QLatin1String questionEscape(nonPath ? "." : "[^/]");

	while (i < wclen) {
		const QChar c = wc[i++];
		switch (c.unicode()) {
			case '*':
				rx += starEscape;
				break;
			case '?':
				rx += questionEscape;
				break;
			case '\\':
			case '$':
			case '(':
			case ')':
			case '+':
			case '.':
			case '^':
			case '{':
			case '|':
			case '}':
				rx += QLatin1Char('\\');
				rx += c;
				break;
			case '[':
				rx += c;
				// Support for the [!abc] negation syntax
				if (i < wclen && wc[i] == QLatin1Char('!')) {
					rx += QLatin1Char('^');
					++i;
				}
				// A ']' directly after '[' (or '[!') is literal
				if (i < wclen && wc[i] == QLatin1Char(']')) {
					rx += wc[i++];
				}
				while (i < wclen && wc[i] != QLatin1Char(']')) {
					if (!nonPath && wc[i] == QLatin1Char('/')) {
						return QString();  // wildcard classes may not cross path separators
					}
					if (wc[i] == QLatin1Char('\\')) {
						rx += QLatin1Char('\\');
					}
					rx += wc[i++];
				}
				break;
			default:
				rx += c;
				break;
		}
	}

	if (!(options & UnanchoredWildcardConversion)) {
		rx = anchoredPattern(rx);
	}

	return rx;
}

QRegularExpression QRegularExpression::fromWildcard(const QString &pattern, Qt::CaseSensitivity cs,
	WildcardConversionOptions options)
{
	QRegularExpression::PatternOptions reOptions = cs == Qt::CaseInsensitive
		? QRegularExpression::CaseInsensitiveOption
		: QRegularExpression::NoPatternOption;
	return QRegularExpression(wildcardToRegularExpression(pattern, options), reOptions);
}


/*
 * QRegularExpressionMatch
 */

QRegularExpressionMatch::QRegularExpressionMatch()
	: d(new QRegularExpressionMatchPrivate)
{}

QRegularExpressionMatch::QRegularExpressionMatch(QRegularExpressionMatchPrivate *priv)
	: d(priv)
{}

QRegularExpressionMatch::QRegularExpressionMatch(const QRegularExpressionMatch &other) = default;
QRegularExpressionMatch::~QRegularExpressionMatch() = default;
QRegularExpressionMatch &QRegularExpressionMatch::operator=(const QRegularExpressionMatch &other) = default;

QRegularExpression QRegularExpressionMatch::regularExpression() const
{ return d->re; }

QRegularExpression::MatchType QRegularExpressionMatch::matchType() const
{ return d->matchType; }

QRegularExpression::MatchOptions QRegularExpressionMatch::matchOptions() const
{ return d->matchOptions; }

bool QRegularExpressionMatch::isValid() const
{ return d->valid; }

bool QRegularExpressionMatch::hasMatch() const
{ return d->hasMatch; }

bool QRegularExpressionMatch::hasPartialMatch() const
{ return false; }

int QRegularExpressionMatch::lastCapturedIndex() const
{ return d->lastCapturedIndex; }

QString QRegularExpressionMatch::captured(int nth) const
{
	if (!d->hasMatch || nth < 0 || nth >= d->offsets.count()) {
		return QString();
	}
	const QPair<int, int> &p = d->offsets.at(nth);
	if (p.first == -1) {
		return QString();
	}
	return d->subject.mid(p.first, p.second - p.first);
}

QString QRegularExpressionMatch::captured(const QString &name) const
{
	if (!d->hasMatch || name.isEmpty()) {
		return QString();
	}
	const int index = d->indexForName(name);
	if (index == -1) {
		return QString();
	}
	return captured(index);
}

QStringList QRegularExpressionMatch::capturedTexts() const
{
	QStringList result;
	for (int i = 0; i <= lastCapturedIndex(); ++i) {
		const QString c = captured(i);
		result.append(c.isNull() ? QString::fromLatin1("") : c);
	}
	return result;
}

int QRegularExpressionMatch::capturedStart(int nth) const
{
	if (!d->hasMatch || nth < 0 || nth >= d->offsets.count()) {
		return -1;
	}
	return d->offsets.at(nth).first;
}

int QRegularExpressionMatch::capturedEnd(int nth) const
{
	if (!d->hasMatch || nth < 0 || nth >= d->offsets.count()) {
		return -1;
	}
	return d->offsets.at(nth).second;
}

int QRegularExpressionMatch::capturedLength(int nth) const
{
	const int start = capturedStart(nth);
	if (start == -1) {
		return 0;
	}
	return capturedEnd(nth) - start;
}

int QRegularExpressionMatch::capturedStart(const QString &name) const
{
	const int index = d->hasMatch ? d->indexForName(name) : -1;
	return index == -1 ? -1 : capturedStart(index);
}

int QRegularExpressionMatch::capturedEnd(const QString &name) const
{
	const int index = d->hasMatch ? d->indexForName(name) : -1;
	return index == -1 ? -1 : capturedEnd(index);
}

int QRegularExpressionMatch::capturedLength(const QString &name) const
{
	const int index = d->hasMatch ? d->indexForName(name) : -1;
	return index == -1 ? 0 : capturedLength(index);
}


/*
 * QRegularExpressionMatchIterator
 */

QRegularExpressionMatchIterator::QRegularExpressionMatchIterator()
	: m_matchType(QRegularExpression::NoMatch), m_matchOptions(QRegularExpression::NoMatchOption), m_hasNext(false)
{}

QRegularExpressionMatchIterator::QRegularExpressionMatchIterator(const QRegularExpression &re,
	const QString &subject, int offset, QRegularExpression::MatchType matchType,
	QRegularExpression::MatchOptions matchOptions)
	: m_re(re), m_subject(subject), m_matchType(matchType), m_matchOptions(matchOptions), m_hasNext(false)
{
	m_next = m_re.match(m_subject, offset, m_matchType, m_matchOptions);
	m_hasNext = m_next.hasMatch();
}

QRegularExpressionMatchIterator::QRegularExpressionMatchIterator(const QRegularExpressionMatchIterator &other) = default;
QRegularExpressionMatchIterator::~QRegularExpressionMatchIterator() = default;
QRegularExpressionMatchIterator &QRegularExpressionMatchIterator::operator=(const QRegularExpressionMatchIterator &other) = default;

bool QRegularExpressionMatchIterator::isValid() const
{ return m_next.isValid(); }

bool QRegularExpressionMatchIterator::hasNext() const
{ return m_hasNext; }

QRegularExpressionMatch QRegularExpressionMatchIterator::peekNext() const
{
	if (!m_hasNext) {
		qWarning("QRegularExpressionMatchIterator::peekNext() called on an iterator already at end");
	}
	return m_next;
}

QRegularExpressionMatch QRegularExpressionMatchIterator::next()
{
	if (!m_hasNext) {
		qWarning("QRegularExpressionMatchIterator::next() called on an iterator already at end");
		return QRegularExpressionMatch();
	}
	const QRegularExpressionMatch current = m_next;
	findNext();
	return current;
}

void QRegularExpressionMatchIterator::findNext()
{
	// Qt's zero-length-match advancement: after an empty match, retry at the
	// same offset with PCRE2_NOTEMPTY_ATSTART|PCRE2_ANCHORED; if that finds
	// nothing, bump the start by one code unit (two when that would split a
	// surrogate pair) and resume normal matching.
	const int start = m_next.capturedStart(0);
	const int end = m_next.capturedEnd(0);

	if (end > start) {
		m_next = m_re.match(m_subject, end, m_matchType, m_matchOptions);
		m_hasNext = m_next.hasMatch();
		return;
	}

	// Previous match was empty
	QRegularExpressionMatch retry(doMatch(m_re, m_re.d->code, m_subject, end, m_matchType,
		m_matchOptions, PCRE2_NOTEMPTY_ATSTART | PCRE2_ANCHORED));
	if (retry.hasMatch()) {
		m_next = retry;
		m_hasNext = true;
		return;
	}

	int nextStart = end + 1;
	if (nextStart < m_subject.length()
		&& m_subject.at(end).isHighSurrogate()
		&& m_subject.at(nextStart).isLowSurrogate()) {
		++nextStart;
	}
	if (nextStart > m_subject.length()) {
		m_hasNext = false;
		m_next = QRegularExpressionMatch();
		return;
	}
	m_next = m_re.match(m_subject, nextStart, m_matchType, m_matchOptions);
	m_hasNext = m_next.hasMatch();
}
