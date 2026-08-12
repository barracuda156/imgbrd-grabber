#include "QTimeZone"

#include <QRegExp>
#include <QString>


QTimeZone::QTimeZone(const QByteArray &ianaId)
	: m_valid(false), m_offsetSeconds(0)
{
	QString id = QString::fromLatin1(ianaId).trimmed();
	if (id.isEmpty()) {
		return;
	}

	if (id.compare(QLatin1String("UTC"), Qt::CaseInsensitive) == 0
		|| id == QLatin1String("Z")) {
		m_valid = true;
		return;
	}

	// Accept "UTC+9", "UTC-04:00", "GMT+0900", bare "+09:00"/"-0430"
	if (id.startsWith(QLatin1String("UTC"), Qt::CaseInsensitive)
		|| id.startsWith(QLatin1String("GMT"), Qt::CaseInsensitive)) {
		id = id.mid(3);
	}
	QRegExp offsetRx(QLatin1String("^([+-])(\\d{1,2}):?(\\d{2})?$"));
	if (offsetRx.exactMatch(id)) {
		const int sign = offsetRx.cap(1) == QLatin1String("-") ? -1 : 1;
		const int hours = offsetRx.cap(2).toInt();
		const int minutes = offsetRx.cap(3).toInt();
		if (hours <= 14 && minutes < 60) {
			m_offsetSeconds = sign * (hours * 3600 + minutes * 60);
			m_valid = true;
		}
	}
}

QDateTime QTimeZone::convert(const QDateTime &dt) const
{
	if (!m_valid) {
		return dt;
	}
	// Shift the wall-clock fields to zone time, then declare the offset so
	// the represented instant is unchanged
	QDateTime result = dt.toUTC().addSecs(m_offsetSeconds);
	result.setUtcOffset(m_offsetSeconds);
	return result;
}
