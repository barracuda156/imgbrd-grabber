#include <QMap>
#include <QNetworkRequest>
#include <QScopedPointer>
#include <QUrl>
#include "auth/oauth1-auth.h"
#include "login/oauth1-login.h"
#include "login/oauth1-signature.h"
#include "mixed-settings.h"
#include "models/profile.h"
#include "models/site.h"
#include "network/network-manager.h"
#include "catch.h"
#include "source-helpers.h"


static QMap<QString, QString> parseAuthorizationHeader(const QString &header)
{
	QMap<QString, QString> ret;
	const QStringList parts = header.mid(QString("OAuth ").length()).split(", ");
	for (const QString &part : parts) {
		const int eq = part.indexOf('=');
		const QString key = part.left(eq);
		const QString value = part.mid(eq + 2, part.length() - eq - 3); // strip the surrounding quotes
		ret.insert(key, QUrl::fromPercentEncoding(value.toUtf8()));
	}
	return ret;
}


TEST_CASE("OAuth1Login")
{
	setupSource("Danbooru (2.0)");
	setupSite("Danbooru (2.0)", "danbooru.donmai.us");

	const QScopedPointer<Profile> profile(makeProfile());
	Site *site = profile->getSites().value("danbooru.donmai.us");
	REQUIRE(site != nullptr);

	NetworkManager accessManager;
	MixedSettings *settings = site->settings();
	settings->setValue("auth/consumerKey", "consumerKey");
	settings->setValue("auth/consumerSecret", "consumerSecret");
	settings->setValue("auth/accessToken", "accessToken");
	settings->setValue("auth/accessTokenSecret", "accessTokenSecret");

	OAuth1Auth auth("oauth1", "/oauth/initiate", "/oauth/authorize", "/oauth/token", "hmac-sha1");
	OAuth1Login login(&auth, site, &accessManager, settings);

	SECTION("Testable")
	{
		REQUIRE(login.isTestable());

		OAuth1Auth incompleteAuth("oauth1", "", "", "", "hmac-sha1");
		OAuth1Login incompleteLogin(&incompleteAuth, site, &accessManager, settings);
		REQUIRE(!incompleteLogin.isTestable());
	}

	SECTION("ComplementRequest")
	{
		QNetworkRequest request(QUrl::fromEncoded("https://danbooru.donmai.us/posts.json?limit=20&tags=rating%3Asafe"));
		login.complementRequest(&request);

		const QString header = QString::fromUtf8(request.rawHeader("Authorization"));
		REQUIRE(header.startsWith("OAuth "));

		const QMap<QString, QString> params = parseAuthorizationHeader(header);
		REQUIRE(params.value("oauth_consumer_key") == QString("consumerKey"));
		REQUIRE(params.value("oauth_token") == QString("accessToken"));
		REQUIRE(params.value("oauth_signature_method") == QString("HMAC-SHA1"));
		REQUIRE(params.value("oauth_version") == QString("1.0"));
		REQUIRE(!params.value("oauth_timestamp").isEmpty());
		REQUIRE(!params.value("oauth_nonce").isEmpty());
		REQUIRE(!params.value("oauth_signature").isEmpty());

		// The signature must verify against the header's own timestamp and nonce
		OAuth1Signature::Params sigParams;
		sigParams.append(qMakePair(QString("oauth_consumer_key"), params.value("oauth_consumer_key")));
		sigParams.append(qMakePair(QString("oauth_token"), params.value("oauth_token")));
		sigParams.append(qMakePair(QString("oauth_signature_method"), params.value("oauth_signature_method")));
		sigParams.append(qMakePair(QString("oauth_timestamp"), params.value("oauth_timestamp")));
		sigParams.append(qMakePair(QString("oauth_nonce"), params.value("oauth_nonce")));
		sigParams.append(qMakePair(QString("oauth_version"), params.value("oauth_version")));
		const QByteArray expected = OAuth1Signature::signature(OAuth1Signature::HmacSha1, "GET", request.url(), sigParams, "consumerSecret", "accessTokenSecret");
		REQUIRE(params.value("oauth_signature") == QString::fromLatin1(expected));
	}
}
