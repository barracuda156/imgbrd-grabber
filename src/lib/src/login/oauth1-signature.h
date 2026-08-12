#ifndef OAUTH1_SIGNATURE_H
#define OAUTH1_SIGNATURE_H

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>


class QUrl;

/**
 * RFC 5849 ("The OAuth 1.0 Protocol") request signing primitives.
 *
 * Qt4 has no QtNetworkAuth (QOAuth1) and no QMessageAuthenticationCode, so the
 * whole signing pipeline lives here: percent-encoding (section 3.6), parameter
 * normalization and signature base string (section 3.4.1), HMAC-SHA1 (section
 * 3.4.2) and PLAINTEXT (section 3.4.4) signatures, and the Authorization
 * header form (section 3.5.1). Unit-tested against the RFC's printed vectors
 * in oauth1-signature-test.cpp.
 */
namespace OAuth1Signature
{
	using Params = QList<QPair<QString, QString>>;

	enum SignatureMethod { HmacSha1, PlainText };

	// RFC 3986 percent-encoding of the UTF-8 bytes, leaving exactly the unreserved set (RFC 5849 section 3.6)
	QByteArray percentEncode(const QString &value);

	// 'application/x-www-form-urlencoded' parsing ('+' is a space); used for URL queries and credential responses
	Params parseFormUrlEncoded(const QByteArray &data);

	// HMAC per RFC 2104 over SHA-1, returning the raw 20-byte digest
	QByteArray hmacSha1(QByteArray key, const QByteArray &message);

	// The URL's own query parameters are included automatically; 'parameters' carries the oauth_* protocol parameters and any form-urlencoded body parameters
	QByteArray signatureBaseString(const QByteArray &httpMethod, const QUrl &url, Params parameters);

	QByteArray signingKey(const QString &consumerSecret, const QString &tokenSecret);

	// Base64 HMAC-SHA1 signature, or the signing key itself for PLAINTEXT
	QByteArray signature(SignatureMethod method, const QByteArray &httpMethod, const QUrl &url, const Params &parameters, const QString &consumerSecret, const QString &tokenSecret);

	QByteArray authorizationHeader(const Params &oauthParams);

	// Random value suitable for oauth_nonce (RFC 5849 section 3.3)
	QString nonce();
}

#endif // OAUTH1_SIGNATURE_H
