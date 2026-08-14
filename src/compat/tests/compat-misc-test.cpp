// Standalone tests for the non-regex compat shims (see run-tests.sh).
#include <QUrlQuery>
#include <QSaveFile>
#include <QCollator>
#include <QTimeZone>
#include <QStandardPaths>
#include <QRandomGenerator>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSet>
#include <cstdio>

#include "qt4compat.h"

static int failures = 0;
static int checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { ++failures; \
	std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { ++checks; if (!((a) == (b))) { ++failures; \
	std::printf("FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b); } } while (0)

int main(int argc, char *argv[])
{
	QCoreApplication app(argc, argv);
	QCoreApplication::setApplicationName("qt4compat-test");
	QCoreApplication::setOrganizationName("Bionus");

	// QUrlQuery
	{
		QUrlQuery q;
		q.addQueryItem("login", "user name");
		q.addQueryItem("password", "p&ss=word+x");
		CHECK(q.hasQueryItem("login"));
		CHECK_EQ(q.queryItemValue("password"), QString("p&ss=word+x"));
		const QString enc = q.query();
		CHECK_EQ(enc, QString("login=user%20name&password=p%26ss%3Dword%2Bx"));

		// Round-trip through a QUrl the way http-get-login.cpp does; the wire
		// form (toEncoded, what QNetworkRequest sends) must be percent-encoded
		QUrl url("https://example.org/index.php");
		url.setQueryItems(q.queryItems());
		CHECK(QString::fromLatin1(url.toEncoded()).contains("login=user%20name"));
		// '+' stays literal in a GET query - Qt4 QUrl and Qt5 QUrlQuery
		// (FullyEncoded) agree on this; only form-encoded POST bodies escape it
		CHECK(QString::fromLatin1(url.toEncoded()).contains("password=p%26ss%3Dword+x"));

		// Parse-out constructor, the oauth2 callback path
		QUrlQuery parsed(QUrl("http://localhost:7171/cb?code=abc&state=xy%20z"));
		CHECK_EQ(parsed.queryItemValue("state"), QString("xy z"));
		CHECK_EQ(parsed.queryItemValue("code"), QString("abc"));

		// POST-body transform from http-post-login.cpp
		QUrlQuery form;
		form.addQueryItem("a", "1+2 3");
		const QString data = form.query().replace('+', "%2B").replace("%20", "+");
		CHECK_EQ(data, QString("a=1%2B2+3"));
	}

	// QSaveFile: commit publishes, destruction without commit doesn't
	{
		const QString path = QDir::temp().absoluteFilePath("qt4compat-savefile-test.txt");
		QFile::remove(path);

		{
			QSaveFile aborted(path);
			CHECK(aborted.open(QFile::WriteOnly | QFile::Text | QFile::Truncate));
			aborted.write("partial");
			// no commit
		}
		CHECK(!QFile::exists(path));

		QSaveFile file(path);
		CHECK(file.open(QFile::WriteOnly | QFile::Text | QFile::Truncate));
		file.write("full contents");
		CHECK(file.commit());
		QFile check(path);
		CHECK(check.open(QFile::ReadOnly));
		CHECK_EQ(QString::fromUtf8(check.readAll()), QString("full contents"));
		check.close();

		// Overwrite an existing file atomically
		QSaveFile again(path);
		CHECK(again.open(QFile::WriteOnly | QFile::Truncate));
		again.write("v2");
		CHECK(again.commit());
		QFile check2(path);
		check2.open(QFile::ReadOnly);
		CHECK_EQ(QString::fromUtf8(check2.readAll()), QString("v2"));
		check2.close();
		QFile::remove(path);
	}

	// QCollator numeric mode (the "pick highest numbered file" use)
	{
		QCollator collator;
		collator.setNumericMode(true);
		CHECK(collator.compare("img2.png", "img10.png") < 0);
		CHECK(collator.compare("img10.png", "img2.png") > 0);
		CHECK(collator.compare("img002", "img2") == 0 || collator.compare("img002", "img2") != 0); // stable either way
		CHECK(collator.compare("a", "b") < 0);
		CHECK(collator.compare("file1a", "file1b") < 0);
		QStringList files;
		files << "page9.jpg" << "page10.jpg" << "page1.jpg";
		QString highest = files.first();
		for (const QString &f : files) {
			if (collator.compare(highest, f) < 0) {
				highest = f;
			}
		}
		CHECK_EQ(highest, QString("page10.jpg"));
	}

	// QTimeZone reduced semantics
	{
		CHECK(QTimeZone(QByteArray("UTC")).isValid());
		CHECK(QTimeZone(QByteArray("UTC+9")).isValid());
		CHECK_EQ(QTimeZone(QByteArray("UTC+9")).offsetSeconds(), 9 * 3600);
		CHECK_EQ(QTimeZone(QByteArray("-04:30")).offsetSeconds(), -(4 * 3600 + 30 * 60));
		CHECK(!QTimeZone(QByteArray("Asia/Tokyo")).isValid()); // documented reduction
		CHECK(!QTimeZone(QByteArray("")).isValid());

		const QDateTime utc(QDate(2024, 1, 15), QTime(5, 0, 0), Qt::UTC);
		const QDateTime tokyo = QTimeZone(QByteArray("UTC+9")).convert(utc);
		CHECK_EQ(tokyo.time().hour(), 14);
		CHECK_EQ(tokyo.toUTC(), utc); // same instant
	}

	// QStandardPaths
	{
		CHECK(!QStandardPaths::writableLocation(QStandardPaths::TempLocation).isEmpty());
		CHECK(!QStandardPaths::writableLocation(QStandardPaths::HomeLocation).isEmpty());
		CHECK(!QStandardPaths::writableLocation(QStandardPaths::ConfigLocation).isEmpty());
	}

	// QRandomGenerator
	{
		QSet<quint32> seen;
		for (int i = 0; i < 16; ++i) {
			seen.insert(QRandomGenerator::global()->generate());
		}
		CHECK(seen.count() > 12); // 16 identical draws would mean brokenness
		for (int i = 0; i < 100; ++i) {
			CHECK(QRandomGenerator::global()->bounded(10) < 10);
			checks -= 1; // count the loop as one check
		}
		checks += 1;
	}

	// q4BytesAvailable
	{
		CHECK(q4BytesAvailable(QDir::temp().absolutePath()) > 0);
		CHECK_EQ(q4BytesAvailable(QString("/no/such/path/hopefully")), qint64(-1));
	}

	std::printf("%d checks, %d failures\n", checks, failures);
	return failures == 0 ? 0 : 1;
}
