// Compiles every regex pattern the site scripts pass to the Grabber bridge
// (extracted from compiled model.js/helper.js) through the PCRE2-backed shim.
// Input: one JSON object per line with a "pattern" key (see extract-patterns.js
// in the session notes / QT4_PORT_PROGRESS.md for the extractor).
#include <QRegularExpression>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QTextStream>
#include <cstdio>

int main(int argc, char *argv[])
{
	if (argc < 2) {
		std::printf("usage: site-pattern-sweep <patterns.jsonl>\n");
		return 2;
	}

	QFile f(QString::fromLocal8Bit(argv[1]));
	if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
		std::printf("cannot open %s\n", argv[1]);
		return 2;
	}

	int total = 0;
	int failed = 0;
	int named = 0;
	QTextStream in(&f);
	in.setCodec("UTF-8");
	while (!in.atEnd()) {
		const QString line = in.readLine().trimmed();
		if (line.isEmpty()) {
			continue;
		}
		const QJsonDocument doc = QJsonDocument::fromJson(line.toUtf8());
		const QString pattern = doc.object().value("pattern").toString();
		++total;

		// The bridge always compiles with DotMatchesEverythingOption
		// (javascript-grabber-helper.cpp:25)
		const QRegularExpression re(pattern, QRegularExpression::DotMatchesEverythingOption);
		if (!re.isValid()) {
			++failed;
			std::printf("FAIL [%s @%d: %s]\n    %s\n",
				doc.object().value("file").toString().toUtf8().constData(),
				re.patternErrorOffset(),
				re.errorString().toUtf8().constData(),
				pattern.toUtf8().constData());
			continue;
		}
		if (!re.namedCaptureGroups().join(QString()).isEmpty()) {
			++named;
		}
	}

	std::printf("%d patterns: %d compile, %d fail (%d with named groups)\n",
		total, total - failed, failed, named);
	return failed == 0 ? 0 : 1;
}
