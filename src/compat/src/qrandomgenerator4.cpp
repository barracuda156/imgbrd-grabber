#include "QRandomGenerator"

#include <QDateTime>
#include <QGlobalStatic>

#include <cstdio>
#include <cstdlib>
#include <cstring>


// Read entropy from /dev/urandom (present on every target: macOS 10.6+,
// Linux). Deliberately NOT OpenSSL's RAND_bytes: Qt4's QtNetwork already
// carries its own OpenSSL for TLS, and linking a second copy into the app for
// this one function put two OpenSSL generations in one process on macOS,
// corrupting the heap. Opened per call - callers are low-frequency
// (UUID/nonce generation), not bulk consumers.
static bool systemRandom(void *buf, size_t len)
{
	FILE *f = std::fopen("/dev/urandom", "rb");
	if (f == nullptr) {
		return false;
	}
	const bool ok = std::fread(buf, 1, len, f) == len;
	std::fclose(f);
	return ok;
}

QRandomGenerator *QRandomGenerator::global()
{
	static QRandomGenerator instance;
	return &instance;
}

quint32 QRandomGenerator::generate()
{
	quint32 v;
	if (systemRandom(&v, sizeof(v))) {
		return v;
	}
	// /dev/urandom unreadable means no entropy source at all; degrade loudly
	qWarning("QRandomGenerator compat: /dev/urandom unavailable, falling back to qrand()");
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
