// Standalone test for the PCRE2-backed QRegularExpression shim.
// Build/run (Linux, deb-extracted Qt4 + locally built pcre2-16):
//   see src/compat/tests/run-tests.sh
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <cstdio>

static int failures = 0;
static int checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; \
	std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { ++checks; if (!((a) == (b))) { ++failures; \
	std::printf("FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b); } } while (0)

int main()
{
	// 1. Basic match, captures
	{
		QRegularExpression re("(\\d+)-(\\d+)");
		CHECK(re.isValid());
		QRegularExpressionMatch m = re.match("size 640-480 px");
		CHECK(m.hasMatch());
		CHECK_EQ(m.captured(0), QString("640-480"));
		CHECK_EQ(m.captured(1), QString("640"));
		CHECK_EQ(m.captured(2), QString("480"));
		CHECK_EQ(m.capturedStart(0), 5);
		CHECK_EQ(m.capturedEnd(0), 12);
		CHECK_EQ(m.capturedLength(1), 3);
		CHECK_EQ(m.lastCapturedIndex(), 2);
	}

	// 2. Named groups + namedCaptureGroups() index order
	{
		QRegularExpression re("(?<user>\\w+)@(\\w+)\\.(?<tld>\\w+)");
		CHECK(re.isValid());
		const QStringList names = re.namedCaptureGroups();
		CHECK_EQ(names.count(), 4);
		CHECK(names.at(0).isEmpty());
		CHECK_EQ(names.at(1), QString("user"));
		CHECK(names.at(2).isEmpty());
		CHECK_EQ(names.at(3), QString("tld"));
		QRegularExpressionMatch m = re.match("john@example.org");
		CHECK(m.hasMatch());
		CHECK_EQ(m.captured("user"), QString("john"));
		CHECK_EQ(m.captured("tld"), QString("org"));
		CHECK_EQ(m.capturedStart("tld"), 13);
	}

	// 3. Non-participating groups
	{
		QRegularExpression re("(a)|(b)");
		QRegularExpressionMatch m = re.match("b");
		CHECK(m.hasMatch());
		CHECK(m.captured(1).isNull());
		CHECK_EQ(m.capturedStart(1), -1);
		CHECK_EQ(m.capturedEnd(1), -1);
		CHECK_EQ(m.capturedLength(1), 0);
		CHECK_EQ(m.captured(2), QString("b"));
		CHECK_EQ(m.lastCapturedIndex(), 2);

		QRegularExpressionMatch m2 = re.match("a");
		CHECK_EQ(m2.lastCapturedIndex(), 1);
		CHECK_EQ(m2.capturedTexts().count(), 2);
	}

	// 4. globalMatch with zero-length matches (Qt advancement algorithm)
	{
		QRegularExpression re("a*");
		QRegularExpressionMatchIterator it = re.globalMatch("bab");
		QStringList found;
		while (it.hasNext()) {
			found << it.next().captured(0);
		}
		CHECK_EQ(found.count(), 4);          // "", "a", "", ""
		CHECK_EQ(found.at(0), QString(""));
		CHECK_EQ(found.at(1), QString("a"));
	}

	// 5. Lazy quantifier (filename engine pattern)
	{
		QRegularExpression re("%(.+?)%");
		QRegularExpressionMatchIterator it = re.globalMatch("%artist% - %copyright%");
		QStringList found;
		while (it.hasNext()) {
			found << it.next().captured(1);
		}
		CHECK_EQ(found.count(), 2);
		CHECK_EQ(found.at(0), QString("artist"));
		CHECK_EQ(found.at(1), QString("copyright"));
	}

	// 6. DotMatchesEverything
	{
		QRegularExpression noDotAll("a.b");
		CHECK(!noDotAll.match("a\nb").hasMatch());
		QRegularExpression dotAll("a.b", QRegularExpression::DotMatchesEverythingOption);
		CHECK(dotAll.match("a\nb").hasMatch());
	}

	// 7. CaseInsensitive + Multiline
	{
		QRegularExpression re("danbooru", QRegularExpression::CaseInsensitiveOption);
		CHECK(re.match("DanBooru").hasMatch());
		QRegularExpression ml("^tag:", QRegularExpression::MultilineOption);
		CHECK(ml.match("first\ntag: value").hasMatch());
	}

	// 8. escape()
	{
		const QString raw = "a.b*c?d[e]f\\g$h 1_2";
		const QString escaped = QRegularExpression::escape(raw);
		QRegularExpression re(QRegularExpression::anchoredPattern(escaped));
		CHECK(re.isValid());
		CHECK(re.match(raw).hasMatch());
		CHECK(!re.match("aXb*c?d[e]f\\g$h 1_2").hasMatch());
	}

	// 9. Wildcards (Qt6 path-aware defaults)
	{
		CHECK(QRegularExpression::fromWildcard("*Position", Qt::CaseInsensitive).match("Windowposition").hasMatch());
		CHECK(!QRegularExpression::fromWildcard("*Position", Qt::CaseInsensitive).match("win/position").hasMatch());
		CHECK(QRegularExpression::fromWildcard("blue_*", Qt::CaseInsensitive).match("blue_dress").hasMatch());
		CHECK(!QRegularExpression::fromWildcard("blue_*", Qt::CaseInsensitive).match("light_blue_dress").hasMatch());
		CHECK(QRegularExpression::fromWildcard("ratio:?:?", Qt::CaseInsensitive).match("ratio:3:4").hasMatch());
	}

	// 10. Non-BMP characters: offsets stay UTF-16 code units
	{
		QString subject = QString::fromUtf8("a\xF0\x9F\x98\x80" "b"); // a😀b
		CHECK_EQ(subject.length(), 4);
		QRegularExpression dot(".");
		QRegularExpressionMatchIterator it = dot.globalMatch(subject);
		QList<int> lengths;
		while (it.hasNext()) {
			QRegularExpressionMatch m = it.next();
			lengths << m.capturedLength(0);
		}
		CHECK_EQ(lengths.count(), 3);
		CHECK_EQ(lengths.at(0), 1);
		CHECK_EQ(lengths.at(1), 2); // surrogate pair = one grapheme, two code units
		CHECK_EQ(lengths.at(2), 1);
	}

	// 11. \w with UCP on non-ASCII (Qt enables UCP by default)
	{
		QRegularExpression re("^\\w+$");
		CHECK(re.match(QString::fromUtf8("caf\xC3\xA9")).hasMatch());
	}

	// 12. Invalid pattern reporting
	{
		QRegularExpression re("(unclosed");
		CHECK(!re.isValid());
		CHECK(re.patternErrorOffset() >= 0);
		CHECK(!re.errorString().isEmpty());
		CHECK(!re.match("anything").hasMatch());
	}

	// 13. QSet<QRegularExpression> (qHash + operator==)
	{
		QSet<QRegularExpression> set;
		set.insert(QRegularExpression::fromWildcard("a*", Qt::CaseInsensitive));
		set.insert(QRegularExpression::fromWildcard("a*", Qt::CaseInsensitive));
		set.insert(QRegularExpression::fromWildcard("b*", Qt::CaseInsensitive));
		CHECK_EQ(set.count(), 2);
		CHECK(set.remove(QRegularExpression::fromWildcard("a*", Qt::CaseInsensitive)));
		CHECK_EQ(set.count(), 1);
	}

	// 14. Site-style named-group pattern (E-Shuushuu / DeviantArt shape) with
	// dotall, named + numbered mix, duplicate-suffix convention (tag_1 etc.)
	{
		QRegularExpression re("<a href=\"(?<url>[^\"]+)\">(?<tag_1>[^<]+)</a>",
			QRegularExpression::DotMatchesEverythingOption);
		CHECK(re.isValid());
		QRegularExpressionMatchIterator it = re.globalMatch(
			"<a href=\"/tags/1\">blue sky</a> junk <a href=\"/tags/2\">green field</a>");
		CHECK(it.hasNext());
		QRegularExpressionMatch m1 = it.next();
		CHECK_EQ(m1.captured("url"), QString("/tags/1"));
		CHECK_EQ(m1.captured("tag_1"), QString("blue sky"));
		CHECK(it.hasNext());
		QRegularExpressionMatch m2 = it.next();
		CHECK_EQ(m2.captured("url"), QString("/tags/2"));
		CHECK(!it.hasNext());
	}

	// 15. match() offset parameter + anchored option
	{
		QRegularExpression re("b+");
		CHECK_EQ(re.match("abba", 2).capturedStart(0), 2);
		CHECK(!re.match("abba", 0, QRegularExpression::NormalMatch,
			QRegularExpression::AnchorAtOffsetMatchOption).hasMatch());
		CHECK(re.match("abba", 1, QRegularExpression::NormalMatch,
			QRegularExpression::AnchorAtOffsetMatchOption).hasMatch());
	}

	// 16. Default-constructed / copies
	{
		QRegularExpression re;
		CHECK(re.isValid()); // empty pattern is valid, matches empty at 0
		CHECK(re.match("x").hasMatch());
		QRegularExpression a("x(y)");
		QRegularExpression b = a;
		b.setPattern("z");
		CHECK_EQ(a.pattern(), QString("x(y)"));
		CHECK_EQ(b.pattern(), QString("z"));
		CHECK(a.match("xy").hasMatch());
		CHECK(b.match("z").hasMatch());
	}

	std::printf("%d checks, %d failures\n", checks, failures);
	return failures == 0 ? 0 : 1;
}
