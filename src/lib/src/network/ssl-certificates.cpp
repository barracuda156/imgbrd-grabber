#include "ssl-certificates.h"
#include <QFile>
#include <QSslCertificate>
#include <QSslSocket>
#include "logger.h"


void installBundledCaCertificates()
{
	// The resource lives in a static library (src/lib); without this the linker
	// can drop the rcc-generated object since nothing else references its symbols,
	// silently leaving ":/certs/cacert.pem" unresolvable at runtime.
	Q_INIT_RESOURCE(certs);

	if (!QSslSocket::supportsSsl()) {
		log(QStringLiteral("Cannot install bundled CA certificates: no SSL support"), Logger::Error);
		return;
	}

	QFile file(":/certs/cacert.pem");
	if (!file.open(QIODevice::ReadOnly)) {
		log(QStringLiteral("Bundled CA certificate file is missing from resources"), Logger::Error);
		return;
	}

	const QList<QSslCertificate> bundled = QSslCertificate::fromData(file.readAll(), QSsl::Pem);
	file.close();

	if (bundled.isEmpty()) {
		log(QStringLiteral("Bundled CA certificate file contains no usable certificates"), Logger::Error);
		return;
	}

	QSslSocket::setDefaultCaCertificates(bundled);
	log(QStringLiteral("Installed %1 bundled CA root certificates").arg(bundled.count()), Logger::Info);
}
