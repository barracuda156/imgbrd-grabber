#include <QUrl>
#include "login/oauth1-signature.h"
#include "catch.h"


using OAuth1Signature::Params;

static QPair<QString, QString> p(const char *key, const char *value)
{
	return qMakePair(QString::fromUtf8(key), QString::fromUtf8(value));
}


TEST_CASE("OAuth1Signature")
{
	SECTION("PercentEncode")
	{
		// RFC 5849 section 3.6: only ALPHA / DIGIT / '-' / '.' / '_' / '~' stay, UTF-8 bytes, uppercase hex
		REQUIRE(OAuth1Signature::percentEncode("abcABC123") == QByteArray("abcABC123"));
		REQUIRE(OAuth1Signature::percentEncode("-._~") == QByteArray("-._~"));
		REQUIRE(OAuth1Signature::percentEncode(" ") == QByteArray("%20"));
		REQUIRE(OAuth1Signature::percentEncode("%") == QByteArray("%25"));
		REQUIRE(OAuth1Signature::percentEncode("&=*") == QByteArray("%26%3D%2A"));
		REQUIRE(OAuth1Signature::percentEncode("\n") == QByteArray("%0A"));
		REQUIRE(OAuth1Signature::percentEncode(QString::fromUtf8("\xC3\xBC")) == QByteArray("%C3%BC"));
		REQUIRE(OAuth1Signature::percentEncode(QString::fromUtf8("\xE2\x98\x83")) == QByteArray("%E2%98%83"));
		REQUIRE(OAuth1Signature::percentEncode("a b+c") == QByteArray("a%20b%2Bc"));
	}

	SECTION("HmacSha1")
	{
		// RFC 2202 test cases 1, 2 and 6 (short key, text key, key longer than the block size)
		REQUIRE(OAuth1Signature::hmacSha1(QByteArray(20, char(0x0B)), "Hi There").toHex() == QByteArray("b617318655057264e28bc0b6fb378c8ef146be00"));
		REQUIRE(OAuth1Signature::hmacSha1("Jefe", "what do ya want for nothing?").toHex() == QByteArray("effcdf6ae5eb2fa2d27416d5f184df9c259a7c79"));
		REQUIRE(OAuth1Signature::hmacSha1(QByteArray(80, char(0xAA)), "Test Using Larger Than Block-Size Key - Hash Key First").toHex() == QByteArray("aa4ae5e15272d00e95705637ce8a3b55ed402112"));
	}

	SECTION("ParseFormUrlEncoded")
	{
		const Params parsed = OAuth1Signature::parseFormUrlEncoded("c2&a3=2+q&b=%3D%253D&empty=");
		REQUIRE(parsed.count() == 4);
		REQUIRE(parsed[0] == p("c2", ""));
		REQUIRE(parsed[1] == p("a3", "2 q"));
		REQUIRE(parsed[2] == p("b", "=%3D"));
		REQUIRE(parsed[3] == p("empty", ""));
	}

	SECTION("SignatureBaseString")
	{
		// RFC 5849 section 3.4.1.1 example (as corrected by errata 2550): query and body parameters
		// mixed with the protocol parameters, duplicate keys sorted by value, double encoding
		Params params;
		params << p("oauth_consumer_key", "9djdj82h48djs9d2")
			<< p("oauth_token", "kkk9d7dh3k39sjv7")
			<< p("oauth_signature_method", "HMAC-SHA1")
			<< p("oauth_timestamp", "137131201")
			<< p("oauth_nonce", "7d8f3e4a");
		params.append(OAuth1Signature::parseFormUrlEncoded("c2&a3=2+q")); // request body

		const QByteArray baseString = OAuth1Signature::signatureBaseString("POST", QUrl::fromEncoded("http://EXAMPLE.COM:80/request?b5=%3D%253D&a3=a&c%40=&a2=r%20b"), params);
		REQUIRE(baseString == QByteArray(
			"POST&http%3A%2F%2Fexample.com%2Frequest&a2%3Dr%2520b%26a3%3D2%2520q"
			"%26a3%3Da%26b5%3D%253D%25253D%26c%2540%3D%26c2%3D%26oauth_consumer_"
			"key%3D9djdj82h48djs9d2%26oauth_nonce%3D7d8f3e4a%26oauth_signature_m"
			"ethod%3DHMAC-SHA1%26oauth_timestamp%3D137131201%26oauth_token%3Dkkk"
			"9d7dh3k39sjv7"));
	}

	SECTION("Rfc5849ExampleFlow")
	{
		// RFC 5849 section 1.2: the printed signatures of the full photos.example.net flow
		Params initiate;
		initiate << p("oauth_consumer_key", "dpf43f3p2l4k3l03")
			<< p("oauth_signature_method", "HMAC-SHA1")
			<< p("oauth_timestamp", "137131200")
			<< p("oauth_nonce", "wIjqoS")
			<< p("oauth_callback", "http://printer.example.com/ready");
		REQUIRE(OAuth1Signature::signature(OAuth1Signature::HmacSha1, "POST", QUrl("https://photos.example.net/initiate"), initiate, "kd94hf93k423kf44", "") == QByteArray("74KNZJeDHnMBp0EMJ9ZHt/XKycU="));

		Params token;
		token << p("oauth_consumer_key", "dpf43f3p2l4k3l03")
			<< p("oauth_token", "hh5s93j4hdidpola")
			<< p("oauth_signature_method", "HMAC-SHA1")
			<< p("oauth_timestamp", "137131201")
			<< p("oauth_nonce", "walatlh")
			<< p("oauth_verifier", "hfdp7dh39dks9884");
		REQUIRE(OAuth1Signature::signature(OAuth1Signature::HmacSha1, "POST", QUrl("https://photos.example.net/token"), token, "kd94hf93k423kf44", "hdhd0244k9j7ao03") == QByteArray("gKgrFCywp7rO0OXSjdot/IHF7IU="));

		Params photos;
		photos << p("oauth_consumer_key", "dpf43f3p2l4k3l03")
			<< p("oauth_token", "nnch734d00sl2jdk")
			<< p("oauth_signature_method", "HMAC-SHA1")
			<< p("oauth_timestamp", "137131202")
			<< p("oauth_nonce", "chapoH");
		REQUIRE(OAuth1Signature::signature(OAuth1Signature::HmacSha1, "GET", QUrl::fromEncoded("http://photos.example.net/photos?file=vacation.jpg&size=original"), photos, "kd94hf93k423kf44", "pfkkdhi9sl3r4s00") == QByteArray("MdpQcU8iPSUjWoN/UDMsK2sui9I="));
	}

	SECTION("TwitterDocumentedExample")
	{
		// The worked example from Twitter's "creating a signature" API documentation,
		// reproduced by independent implementations (e.g. MBS CURL.SetupOAuth docs)
		Params params;
		params << p("status", "Hello Ladies + Gentlemen, a signed OAuth request!")
			<< p("oauth_consumer_key", "xvz1evFS4wEEPTGEFPHBog")
			<< p("oauth_nonce", "kYjzVBB8Y0ZFabxSWbWovY3uYSQ2pTgmZeNu2VS4cg")
			<< p("oauth_signature_method", "HMAC-SHA1")
			<< p("oauth_timestamp", "1318622958")
			<< p("oauth_token", "370773112-GmHxMAgYyLbNEtIKZeRNFsMKPR9EyMZeS9weJAEb")
			<< p("oauth_version", "1.0");
		const QUrl url = QUrl::fromEncoded("https://api.twitter.com/1.1/statuses/update.json?include_entities=true");

		const QByteArray baseString = OAuth1Signature::signatureBaseString("POST", url, params);
		REQUIRE(baseString == QByteArray(
			"POST&https%3A%2F%2Fapi.twitter.com%2F1.1%2Fstatuses%2Fupdate.json&"
			"include_entities%3Dtrue%26oauth_consumer_key%3Dxvz1evFS4wEEPTGEFPHB"
			"og%26oauth_nonce%3DkYjzVBB8Y0ZFabxSWbWovY3uYSQ2pTgmZeNu2VS4cg%26oau"
			"th_signature_method%3DHMAC-SHA1%26oauth_timestamp%3D1318622958%26oa"
			"uth_token%3D370773112-GmHxMAgYyLbNEtIKZeRNFsMKPR9EyMZeS9weJAEb%26oa"
			"uth_version%3D1.0%26status%3DHello%2520Ladies%2520%252B%2520Gentlem"
			"en%252C%2520a%2520signed%2520OAuth%2520request%2521"));

		REQUIRE(OAuth1Signature::signature(OAuth1Signature::HmacSha1, "POST", url, params, "kAcSOqF21Fu85e7zjz7ZN2U4ZRhfV3WpwPAoE3Z7kBw", "LswwdoUaIvS8ltyTt5jkRh4J50vUPVVHtR2YPi5kE") == QByteArray("hCtSmYh+iHYCEqBWrE7C7hYmtUk="));
	}

	SECTION("Plaintext")
	{
		// RFC 5849 section 3.4.4: the signature is the signing key, secrets encoded, no base string
		REQUIRE(OAuth1Signature::signature(OAuth1Signature::PlainText, "POST", QUrl("https://photos.example.net/initiate"), Params(), "djr9rjt0jd78jf88", "jjd999tj88uiths3") == QByteArray("djr9rjt0jd78jf88&jjd999tj88uiths3"));
		REQUIRE(OAuth1Signature::signature(OAuth1Signature::PlainText, "POST", QUrl("https://photos.example.net/initiate"), Params(), "dj r9+rjt&0jd78jf88", "") == QByteArray("dj%20r9%2Brjt%260jd78jf88&"));
	}

	SECTION("AuthorizationHeader")
	{
		Params params;
		params << p("oauth_consumer_key", "9djdj82h48djs9d2")
			<< p("oauth_callback", "http://127.0.0.1:58923/callback")
			<< p("oauth_signature", "a/b+c=");
		REQUIRE(OAuth1Signature::authorizationHeader(params) == QByteArray(R"(OAuth oauth_consumer_key="9djdj82h48djs9d2", oauth_callback="http%3A%2F%2F127.0.0.1%3A58923%2Fcallback", oauth_signature="a%2Fb%2Bc%3D")"));
	}

	SECTION("Nonce")
	{
		const QString first = OAuth1Signature::nonce();
		const QString second = OAuth1Signature::nonce();
		REQUIRE(first.length() == 32);
		REQUIRE(first != second);
	}
}
