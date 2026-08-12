#include "login/oauth1-signature.h"
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QUrl>
#include <algorithm>


QByteArray OAuth1Signature::percentEncode(const QString &value)
{
	static const char hexDigits[] = "0123456789ABCDEF";
	const QByteArray utf8 = value.toUtf8();

	QByteArray ret;
	ret.reserve(utf8.length());
	for (int i = 0; i < utf8.length(); ++i) {
		const auto c = static_cast<unsigned char>(utf8.at(i));
		const bool unreserved = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~';
		if (unreserved) {
			ret.append(static_cast<char>(c));
		} else {
			ret.append('%');
			ret.append(hexDigits[c >> 4]);
			ret.append(hexDigits[c & 0x0F]);
		}
	}
	return ret;
}

OAuth1Signature::Params OAuth1Signature::parseFormUrlEncoded(const QByteArray &data)
{
	Params ret;
	const QList<QByteArray> pairs = data.split('&');
	for (const QByteArray &pair : pairs) {
		if (pair.isEmpty()) {
			continue;
		}
		const int eq = pair.indexOf('=');
		QByteArray key = eq >= 0 ? pair.left(eq) : pair;
		QByteArray value = eq >= 0 ? pair.mid(eq + 1) : QByteArray();
		key.replace('+', ' ');
		value.replace('+', ' ');
		ret.append(qMakePair(QUrl::fromPercentEncoding(key), QUrl::fromPercentEncoding(value)));
	}
	return ret;
}

QByteArray OAuth1Signature::hmacSha1(QByteArray key, const QByteArray &message)
{
	// SHA-1 block size; a longer key is first reduced to its digest (RFC 2104)
	const int blockSize = 64;
	if (key.length() > blockSize) {
		key = QCryptographicHash::hash(key, QCryptographicHash::Sha1);
	}

	QByteArray innerPad(blockSize, char(0x36));
	QByteArray outerPad(blockSize, char(0x5C));
	for (int i = 0; i < key.length(); ++i) {
		innerPad[i] = static_cast<char>(innerPad.at(i) ^ key.at(i));
		outerPad[i] = static_cast<char>(outerPad.at(i) ^ key.at(i));
	}

	const QByteArray innerHash = QCryptographicHash::hash(innerPad + message, QCryptographicHash::Sha1);
	return QCryptographicHash::hash(outerPad + innerHash, QCryptographicHash::Sha1);
}

static QString baseStringUri(const QUrl &url)
{
	// RFC 5849 section 3.4.1.2: lowercase scheme and host, omit default ports, keep the path, drop query and fragment
	const QString scheme = url.scheme().toLower();
	QString ret = scheme + "://" + url.host().toLower();

	const int port = url.port();
	if (port > 0 && !((scheme == QLatin1String("http") && port == 80) || (scheme == QLatin1String("https") && port == 443))) {
		ret += ":" + QString::number(port);
	}

	QString path = QString::fromUtf8(url.encodedPath());
	if (path.isEmpty()) {
		path = QLatin1String("/");
	}
	return ret + path;
}

QByteArray OAuth1Signature::signatureBaseString(const QByteArray &httpMethod, const QUrl &url, Params parameters)
{
	// RFC 5849 section 3.4.1.3.1: the URL's query parameters count as request parameters too
	parameters.append(parseFormUrlEncoded(url.encodedQuery()));

	// RFC 5849 section 3.4.1.3.2: encode first, then sort by encoded key with the encoded value as tie-breaker
	QList<QPair<QByteArray, QByteArray>> encoded;
	encoded.reserve(parameters.count());
	for (const QPair<QString, QString> &param : parameters) {
		encoded.append(qMakePair(percentEncode(param.first), percentEncode(param.second)));
	}
	std::sort(encoded.begin(), encoded.end());

	QByteArray normalized;
	for (const QPair<QByteArray, QByteArray> &param : encoded) {
		if (!normalized.isEmpty()) {
			normalized.append('&');
		}
		normalized.append(param.first);
		normalized.append('=');
		normalized.append(param.second);
	}

	return httpMethod.toUpper() + '&' + percentEncode(baseStringUri(url)) + '&' + percentEncode(QString::fromUtf8(normalized));
}

QByteArray OAuth1Signature::signingKey(const QString &consumerSecret, const QString &tokenSecret)
{
	// RFC 5849 section 3.4.2: both secrets are encoded, and the '&' is always present even for empty secrets
	return percentEncode(consumerSecret) + '&' + percentEncode(tokenSecret);
}

QByteArray OAuth1Signature::signature(SignatureMethod method, const QByteArray &httpMethod, const QUrl &url, const Params &parameters, const QString &consumerSecret, const QString &tokenSecret)
{
	const QByteArray key = signingKey(consumerSecret, tokenSecret);

	// RFC 5849 section 3.4.4: the PLAINTEXT signature is the signing key itself, no base string involved
	if (method == PlainText) {
		return key;
	}

	return hmacSha1(key, signatureBaseString(httpMethod, url, parameters)).toBase64();
}

QByteArray OAuth1Signature::authorizationHeader(const Params &oauthParams)
{
	// RFC 5849 section 3.5.1
	QByteArray ret = "OAuth ";
	for (const QPair<QString, QString> &param : oauthParams) {
		if (!ret.endsWith(' ')) {
			ret += ", ";
		}
		ret += percentEncode(param.first) + "=\"" + percentEncode(param.second) + "\"";
	}
	return ret;
}

QString OAuth1Signature::nonce()
{
	// 16 random bytes as hex; entropy comes from the OpenSSL-backed QRandomGenerator shim
	QByteArray bytes;
	bytes.reserve(16);
	for (int i = 0; i < 4; ++i) {
		const quint32 r = QRandomGenerator::global()->generate();
		bytes.append(reinterpret_cast<const char *>(&r), sizeof(r));
	}
	return QString::fromLatin1(bytes.toHex());
}
