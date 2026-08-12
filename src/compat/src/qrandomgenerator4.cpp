#include "QRandomGenerator"

#include <QDateTime>
#include <QGlobalStatic>

#include <cstdlib>
#include <cstring>

#include <openssl/rand.h>


QRandomGenerator *QRandomGenerator::global()
{
	static QRandomGenerator instance;
	return &instance;
}

quint32 QRandomGenerator::generate()
{
	unsigned char buf[4];
	if (RAND_bytes(buf, sizeof(buf)) == 1) {
		quint32 v;
		std::memcpy(&v, buf, sizeof(v));
		return v;
	}
	// RAND_bytes failing means no entropy source at all; degrade loudly
	qWarning("QRandomGenerator compat: RAND_bytes failed, falling back to qrand()");
	static bool seeded = false;
	if (!seeded) {
		qsrand(uint(QDateTime::currentMSecsSinceEpoch() & 0xFFFFFFFF));
		seeded = true;
	}
	return (quint32(qrand()) << 16) ^ quint32(qrand());
}

quint64 QRandomGenerator::generate64()
{
	return (quint64(generate()) << 32) | generate();
}

quint32 QRandomGenerator::bounded(quint32 highest)
{
	if (highest == 0) {
		return 0;
	}
	// Rejection sampling to avoid modulo bias
	const quint32 limit = (0xFFFFFFFFu / highest) * highest;
	quint32 v;
	do {
		v = generate();
	} while (v >= limit);
	return v % highest;
}
