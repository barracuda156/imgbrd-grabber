#include <QSslSocket>
#include "catch.h"
#include "network/ssl-certificates.h"


TEST_CASE("SSL certificates")
{
	SECTION("Bundled CA certificates install as the default set")
	{
		if (!QSslSocket::supportsSsl()) {
			SUCCEED("SSL not supported in this environment, skipping");
			return;
		}

		installBundledCaCertificates();

		const QList<QSslCertificate> certs = QSslSocket::defaultCaCertificates();
		REQUIRE(certs.count() > 100);
	}
}
