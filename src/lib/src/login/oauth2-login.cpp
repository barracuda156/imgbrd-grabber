#include "login/oauth2-login.h"
#ifdef Q_OS_MAC
	#include <CommonCrypto/CommonDigest.h>
#else
	#include <openssl/evp.h>
#endif
#include <QByteArray>
#include <QCryptographicHash>
#include <QDataStream>
#include <QDesktopServices>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRandomGenerator>
#include <QUrl>
#include "auth/oauth2-auth.h"
#include "logger.h"
#include "login/oauth-callback-server.h"
#include "mixed-settings.h"
#include "models/site.h"
#include "network/network-manager.h"
#include "network/network-reply.h"


OAuth2Login::OAuth2Login(OAuth2Auth *auth, Site *site, NetworkManager *manager, MixedSettings *settings)
	: m_auth(auth), m_site(site), m_manager(manager), m_settings(settings)
{
	m_accessToken = m_settings->value("auth/accessToken").toString();
	m_refreshToken = m_settings->value("auth/refreshToken").toString();
	m_accessTokenExpiration = m_settings->value("auth/accessTokenExpiration").toDateTime();
	m_refreshTokenExpiration = m_settings->value("auth/refreshTokenExpiration").toDateTime();
}

bool OAuth2Login::isTestable() const
{
	return !m_auth->tokenUrl().isEmpty()
		&& ((m_auth->authType() != "authorization_code" && m_auth->authType() != "pkce") || !m_auth->authorizationUrl().isEmpty());
}

QString toUrlBase64(const QByteArray &data)
{
	QString ret = data.toBase64();
	ret.replace('+', '-').replace('/', '_');
	while (ret.endsWith('=')) {
		ret.chop(1);
	}
	return ret;
}

// https://www.oauth.com/oauth2-servers/access-tokens/client-credentials/
void OAuth2Login::loginClientCredentials()
{
	QList<QStrP> body;
	body << QStrP("grant_type", "client_credentials");

	postRequest(body);
}

// https://www.oauth.com/oauth2-servers/access-tokens/password-grant/
void OAuth2Login::loginPassword()
{
	const QString pseudo = m_settings->value("auth/pseudo").toString();
	const QString password = m_settings->value("auth/password").toString();

	// Fix for Pixiv (issue #1765)
	// TODO(Bionus): do this correctly in the JS file
	QMap<QString, QByteArray> headers;
	QString time = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
	QString hash = time + "28c1fdd170a5204386cb1313c7077b34f83e4aaf4aa829ce78c231e05b0bae2c";
	headers.insert("X-Client-Time", time.toLatin1());
	headers.insert("X-Client-Hash", QCryptographicHash::hash(hash.toLatin1(), QCryptographicHash::Md5).toHex());

	QList<QStrP> body;
	body << QStrP("grant_type", "password");
	body << QStrP("username", pseudo);
	body << QStrP("password", password);

	postRequest(body, headers);
}

// Similar to "password" but using a JSON body instead
void OAuth2Login::loginPasswordJson()
{
	QNetworkRequest request(m_site->fixUrl(m_auth->tokenUrl()));

	// Build headers
	m_site->setRequestHeaders(request);
	request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

	// Build body
	QJsonObject bodyJson;
	bodyJson["login"] = m_settings->value("auth/pseudo").toString();
	bodyJson["password"] = m_settings->value("auth/password").toString();
	QJsonDocument jsonDoc(bodyJson);
	const QByteArray data = jsonDoc.toJson();

	// Post request and wait for a reply
	m_tokenReply = m_manager->post(request, data);
	connect(m_tokenReply, SIGNAL(finished()), this, SLOT(loginFinished()));
}

void OAuth2Login::postRequest(QList<QStrP> body, QMap<QString, QByteArray> headers)
{
	QNetworkRequest request(m_site->fixUrl(m_auth->tokenUrl()));

	// Client authentication
	const QString consumerKey = m_settings->value("auth/consumerKey").toString();
	const QString consumerSecret = m_settings->value("auth/consumerSecret").toString();
	if (!consumerKey.isEmpty() && !consumerSecret.isEmpty()) {
		const QString clientAuthentication = m_auth->clientAuthentication();
		if (clientAuthentication == "header") {
			const QByteArray bearerCredentials = QUrl::toPercentEncoding(consumerKey) + ":" + QUrl::toPercentEncoding(consumerSecret);
			const QByteArray base64BearerCredentials = bearerCredentials.toBase64();
			headers.insert("Authorization", "Basic " + base64BearerCredentials);
		} else {
			body << QStrP("client_id", consumerKey);
			body << QStrP("client_secret", consumerSecret);
		}
	}

	// Scopes
	const QStringList scopes = m_auth->scopes();
	if (!scopes.isEmpty()) {
		body << QStrP("scope", scopes.join(" "));
	}

	// Build headers
	m_site->setRequestHeaders(request);
	for (auto it = headers.constBegin(); it != headers.constEnd(); ++it) {
		request.setRawHeader(it.key().toLatin1(), it.value());
	}

	// Build body
	QString bodyStr;
	for (const QStrP &pair : body) {
		bodyStr += (!bodyStr.isEmpty() ? "&" : "") + pair.first + "=" + QUrl::toPercentEncoding(pair.second);
	}
	const QByteArray data = bodyStr.toUtf8();
	request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded;charset=UTF-8");

	// Post request and wait for a reply
	m_tokenReply = m_manager->post(request, data);
	connect(m_tokenReply, SIGNAL(finished()), this, SLOT(loginFinished()));
}

// Qt4's QCryptographicHash stops at SHA-1. On macOS use CommonCrypto (part of
// libSystem) rather than OpenSSL: Qt4's QtNetwork already carries its own
// OpenSSL, and linking a second copy into the app put two OpenSSL generations
// in one process, corrupting the heap ("pointer being freed was not
// allocated" at startup, crashes later).
#ifdef Q_OS_MAC
static QByteArray sha256(const QByteArray &data)
{
	unsigned char digest[CC_SHA256_DIGEST_LENGTH];
	CC_SHA256(data.constData(), static_cast<CC_LONG>(data.length()), digest);
	return QByteArray(reinterpret_cast<const char *>(digest), CC_SHA256_DIGEST_LENGTH);
}
#else
static QByteArray sha256(const QByteArray &data)
{
	unsigned char digest[EVP_MAX_MD_SIZE];
	unsigned int length = 0;
	EVP_Digest(data.constData(), static_cast<size_t>(data.length()), digest, &length, EVP_sha256(), nullptr);
	return QByteArray(reinterpret_cast<const char *>(digest), static_cast<int>(length));
}
#endif

// Base64 of n rounds of 4 random bytes
static QString randomUrlBase64(int rounds)
{
	QByteArray bytes;
	QDataStream stream(&bytes, QIODevice::WriteOnly);
	for (int i = 0; i < rounds; ++i) {
		stream << QRandomGenerator::global()->generate();
	}
	return toUrlBase64(bytes);
}

// https://www.oauth.com/oauth2-servers/access-tokens/authorization-code-request/
void OAuth2Login::loginAuthorizationCode()
{
	const QString consumerKey = m_settings->value("auth/consumerKey").toString();

	if (consumerKey.isEmpty()) {
		log(QStringLiteral("[%1] You need a client ID to go through the OAuth authorization code flow").arg(m_site->url()), Logger::Warning);
		emit loggedIn(Result::Failure);
		return;
	}

	// The Windows-only custom URL protocol handler was dropped along with the Windows build (WP1.0)
	const QString urlProtocol = m_auth->urlProtocol();
	if (!urlProtocol.isEmpty()) {
		log(QStringLiteral("[%1] This OAuth 2 login requires a custom URL protocol, which is only supported on Windows").arg(m_site->url()), Logger::Error);
	}

	// Start a local server to receive the browser redirect
	if (m_callbackServer == nullptr) {
		m_callbackServer = new OAuthCallbackServer(58923, QString(), this);
		connect(m_callbackServer, SIGNAL(callbackReceived(QVariantMap)), this, SLOT(authorizationCallbackReceived(QVariantMap)));
	}

	// Ensure the local HTTP server could be started properly
	if (!m_callbackServer->isListening()) {
		log(QStringLiteral("[%1] OAuth2 HTTP handler not started").arg(m_site->url()), Logger::Error);
		emit loggedIn(Result::Failure);

		m_callbackServer->deleteLater();
		m_callbackServer = nullptr;
		return;
	}
	log(QStringLiteral("[%1] OAuth2 HTTP handler listening on port %2").arg(m_site->url(), QString::number(m_callbackServer->serverPort())), Logger::Info);
	m_redirectUri = m_callbackServer->callbackUrl();

	// Generate a base64 from 32 random bytes
	m_codeVerifier = randomUrlBase64(8);

	// Build the authorization request
	QUrl authUrl = m_site->fixUrl(m_auth->authorizationUrl());
	authUrl.addQueryItem("response_type", "code");
	authUrl.addQueryItem("client_id", consumerKey);
	authUrl.addQueryItem("redirect_uri", m_redirectUri);
	const QStringList scopes = m_auth->scopes();
	if (!scopes.isEmpty()) {
		authUrl.addQueryItem("scope", scopes.join(" "));
	}
	authUrl.addQueryItem("state", randomUrlBase64(2));

	// PKCE challenge
	if (m_auth->authType() == "pkce") {
		authUrl.addQueryItem("code_challenge", toUrlBase64(sha256(m_codeVerifier.toLatin1())));
		authUrl.addQueryItem("code_challenge_method", "S256");

		// TODO(Bionus): do this correctly in the JS file
		authUrl.addQueryItem("client", "pixiv-android");
	}

	log(QStringLiteral("[%1] Login with OAuth2 via browser `%2`").arg(m_site->url(), authUrl.toString()), Logger::Info);
	QDesktopServices::openUrl(authUrl);
}

void OAuth2Login::authorizationCallbackReceived(const QVariantMap &values)
{
	if (m_callbackServer == nullptr) {
		return;
	}
	m_callbackServer->close();
	m_callbackServer->deleteLater();
	m_callbackServer = nullptr;

	// The "state" parameter is deliberately not checked - some sites don't support it and drop it on the way back
	const QString code = values.value("code").toString();
	if (code.isEmpty()) {
		log(QStringLiteral("[%1] OAuth2 callback did not contain an authorization code: %2").arg(m_site->url(), values.value("error").toString()), Logger::Warning);
		emit loggedIn(Result::Failure);
		return;
	}

	// Exchange the authorization code for an access token
	const QString consumerKey = m_settings->value("auth/consumerKey").toString();
	const QString consumerSecret = m_settings->value("auth/consumerSecret").toString();

	QString redirectUri = m_redirectUri;
	QList<QStrP> body;
	body << QStrP("grant_type", "authorization_code");
	body << QStrP("code", code);
	body << QStrP("client_id", consumerKey);
	if (!consumerSecret.isEmpty()) {
		body << QStrP("client_secret", consumerSecret);
	}
	if (m_auth->authType() == "pkce") {
		body << QStrP("code_verifier", m_codeVerifier);
		body << QStrP("include_policy", "true");

		const QString redirectUrl = m_auth->redirectUrl();
		if (!redirectUrl.isEmpty()) {
			redirectUri = QString::fromUtf8(m_site->fixUrl(redirectUrl).toEncoded());
		}
	}
	body << QStrP("redirect_uri", redirectUri);

	QNetworkRequest request(m_site->fixUrl(m_auth->tokenUrl()));
	m_site->setRequestHeaders(request);
	request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded;charset=UTF-8");

	QString bodyStr;
	for (const QStrP &pair : body) {
		bodyStr += (!bodyStr.isEmpty() ? "&" : "") + pair.first + "=" + QUrl::toPercentEncoding(pair.second);
	}

	m_tokenReply = m_manager->post(request, bodyStr.toUtf8());
	connect(m_tokenReply, SIGNAL(finished()), this, SLOT(loginFinished()));
}

void OAuth2Login::login()
{
	// If the current access token is invalid, but we have a valid refresh token, perform a refresh instead of a login flow
	const QDateTime now = QDateTime::currentDateTimeUtc();
	const bool validRefreshToken = !m_refreshToken.isEmpty() && (!m_refreshTokenExpiration.isValid() || m_accessTokenExpiration <= now);
	if (validRefreshToken && (!m_accessTokenExpiration.isValid() || m_accessTokenExpiration <= now)) {
		refresh(true);
		return;
	}

	// If we still have a valid access token, we can skip the login flow
	if (!m_accessToken.isEmpty() && m_accessTokenExpiration > now) {
		emit loggedIn(Result::Success);
		return;
	}

	const QString type = m_auth->authType();
	if (type == "client_credentials") {
		loginClientCredentials();
	} else if (type == "password") {
		loginPassword();
	} else if (type == "password_json") {
		loginPasswordJson();
	} else if (type == "refresh_token") {
		refresh(true);
	} else if (type == "authorization_code" || type == "pkce") {
		loginAuthorizationCode();
	}
}

void OAuth2Login::loginFinished()
{
	const auto result = readResponse(m_tokenReply) ? Result::Success : Result::Failure;
	emit loggedIn(result);
}

void OAuth2Login::basicRefresh()
{
	refresh(false);
}

void OAuth2Login::refresh(bool login)
{
	// Don't try to refresh while a refresh is already in progress
	if (m_refreshing) {
		if (login) {
			m_refreshForLogin = true;
		}
		return;
	}

	log(QStringLiteral("[%1] Refreshing OAuth2 token...").arg(m_site->url()), Logger::Info);

	// Without a refresh token, there's nothing to do
	if (m_refreshToken.isEmpty()) {
		log(QStringLiteral("[%1] Cannot refresh OAuth2 token without a refresh token").arg(m_site->url()), Logger::Warning);
		if (login) {
			emit loggedIn(Result::Failure);
		}
		m_refreshing = false;
		return;
	}

	// Set the refresh status and block other refresh requests until this one is completed
	m_refreshing = true;
	m_refreshForLogin = login;

	QNetworkRequest request(m_site->fixUrl(m_auth->tokenUrl()));
	m_site->setRequestHeaders(request);

	// Build body
	QByteArray data;
	if (m_auth->authType() == "password_json") {
		QJsonObject bodyJson;
		bodyJson["refresh_token"] = m_refreshToken;
		QJsonDocument jsonDoc(bodyJson);

		data = jsonDoc.toJson();
		request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
	} else {
		const QString consumerKey = m_settings->value("auth/consumerKey").toString();
		const QString consumerSecret = m_settings->value("auth/consumerSecret").toString();
		const QList<QStrP> body {
			{ "grant_type", "refresh_token" },
			{ "client_id", consumerKey },
			{ "client_secret", consumerSecret },
			{ "refresh_token", m_refreshToken }
		};

		QString bodyStr;
		for (const QStrP &pair : body) {
			bodyStr += (!bodyStr.isEmpty() ? "&" : "") + pair.first + "=" + pair.second;
		}

		data = bodyStr.toUtf8();
		request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded;charset=UTF-8");
	}

	// Post request and wait for a reply
	m_refreshReply = m_manager->post(request, data);
	connect(m_refreshReply, SIGNAL(finished()), this, SLOT(refreshFinished()));
}

void OAuth2Login::refreshFinished()
{
	const bool ok = readResponse(m_refreshReply);
	m_refreshing = false;

	// If we're not doing a refresh triggered by a login flow, we can stop here and not emit anything
	if (!m_refreshForLogin) {
		return;
	}

	if (!ok) {
		if (m_auth->authType() == "refresh_token") {
			log(QStringLiteral("[%1] Refresh failed").arg(m_site->url()), Logger::Warning);
			emit loggedIn(Result::Failure);
			return;
		}

		log(QStringLiteral("[%1] Refresh failed, clearing tokens and re-trying login...").arg(m_site->url()), Logger::Warning);
		m_accessToken.clear();
		m_settings->remove("auth/accessToken");
		m_refreshToken.clear();
		m_settings->remove("auth/refreshToken");
		m_accessTokenExpiration = QDateTime();
		m_settings->remove("auth/accessTokenExpiration");
		m_refreshTokenExpiration = QDateTime();
		m_settings->remove("auth/refreshTokenExpiration");
		login();
	} else {
		emit loggedIn(Result::Success);
	}
}

/**
 * Extract the "exp" claim from a JSON Web Token.
 * @param jwt The JWT to parse.
 * @return The "exp" claim from the token, parsed as a datetime on success. A null datetime on error.
 */
QDateTime extractJwtExpiration(const QString &jwt)
{
	// Ignore strings that do not look like a JWT
	if (jwt.count('.') != 2) {
		return {};
	}

	// Parse the JWT payload as JSON
	const QStringList parts = jwt.split('.');
	const QJsonDocument jsonPayloadDoc = QJsonDocument::fromJson(QByteArray::fromBase64(parts[1].toUtf8()));
	if (jsonPayloadDoc.isNull()) {
		return {};
	}

	// Extract the "exp" claim from the payload
	const QJsonObject jsonPayload = jsonPayloadDoc.object();
	const QJsonValue jsonExp = jsonPayload.value("exp");
	if (!jsonExp.isUndefined()) {
		QDateTime exp = QDateTime::fromTime_t(jsonExp.toInt()).toUTC();
		if (exp.isValid()) {
			return exp;
		}
	}

	return {};
}

bool OAuth2Login::readResponse(NetworkReply *reply)
{
	const QString result = reply->readAll();
	QJsonParseError parseError;
	const QJsonDocument jsonDocument = QJsonDocument::fromJson(result.toUtf8(), &parseError);

	// Ensure we got a proper JSON
	if (jsonDocument.isNull()) {
		const QString extract = (parseError.offset < 100 ? "" : "...") + result.mid(parseError.offset - 100, 200) + (parseError.offset > result.length() - 100 ? "" : "...");
		log(QStringLiteral("[%1] Error parsing JSON response: %2 at position %3 - %4").arg(m_site->url(), parseError.errorString()).arg(parseError.offset).arg(extract), Logger::Warning);
		return false;
	}

	// Some OAuth2 API wrap their responses in 'response' JSON objects
	QJsonObject jsonObject = jsonDocument.object();
	if (!jsonObject.contains("token_type") && jsonObject.contains("response")) {
		jsonObject = jsonObject.value("response").toObject();
	}

	const QJsonValue tokenType = jsonObject.value("token_type");
	if (tokenType.isUndefined()) {
		const QJsonValue error = jsonObject.value("error");
		if (!error.isUndefined()) {
			log(QStringLiteral("[%1] Error during OAuth2 login: %2").arg(m_site->url(), error.toString()), Logger::Warning);
		} else {
			log(QStringLiteral("[%1] No OAuth2 token type received: %2").arg(m_site->url(), result), Logger::Warning);
		}
		return false;
	}
	if (tokenType.toString().toLower() != QLatin1String("bearer")) {
		log(QStringLiteral("[%1] Wrong OAuth2 token type received (%2).").arg(m_site->url(), tokenType.toString()), Logger::Warning);
		return false;
	}

	m_accessToken = jsonObject.value("access_token").toString();
	m_settings->setValue("auth/accessToken", m_accessToken);
	log(QStringLiteral("[%1] Successfully received OAuth2 access token '%2'").arg(m_site->url(), m_accessToken), Logger::Debug);

	if (jsonObject.contains("refresh_token")) {
		m_refreshToken = jsonObject.value("refresh_token").toString();
		m_refreshTokenExpiration = extractJwtExpiration(m_refreshToken);
		m_settings->setValue("auth/refreshToken", m_refreshToken);
		log(QStringLiteral("[%1] Successfully received OAuth2 refresh token '%2'").arg(m_site->url(), m_refreshToken), Logger::Debug);
	}

	bool expires = jsonObject.contains("expires");
	bool expires_in = jsonObject.contains("expires_in");
	if (expires || expires_in) {
		int expiresSecond = jsonObject.value(expires ? "expires" : "expires_in").toInt();
		m_accessTokenExpiration = QDateTime::currentDateTime().addSecs(expiresSecond);
	} else {
		m_accessTokenExpiration = extractJwtExpiration(m_accessToken);
	}

	if (!m_accessTokenExpiration.isNull()) {
		const int expiresSecond = QDateTime::currentDateTime().secsTo(m_accessTokenExpiration);
		QTimer::singleShot((expiresSecond / 2) * 1000, this, SLOT(basicRefresh()));
		log(QStringLiteral("[%1] Token will expire at '%2'").arg(m_site->url(), m_accessTokenExpiration.toString("yyyy-MM-dd HH:mm:ss")), Logger::Debug);
		m_settings->setValue("auth/accessTokenExpiration", m_accessTokenExpiration);
	} else {
		m_settings->remove("auth/accessTokenExpiration");
	}

	if (!m_refreshTokenExpiration.isNull()) {
		m_settings->setValue("auth/refreshTokenExpiration", m_refreshTokenExpiration);
	} else {
		m_settings->remove("auth/refreshTokenExpiration");
	}

	return true;
}

void OAuth2Login::complementRequest(QNetworkRequest *request) const
{
	// Trigger a token refresh in the background if the access token is expired and we have a valid refresh token
	const QDateTime now = QDateTime::currentDateTimeUtc();
	const bool validRefreshToken = !m_refreshToken.isEmpty() && (!m_refreshTokenExpiration.isValid() || m_accessTokenExpiration <= now);
	if (validRefreshToken && (!m_accessTokenExpiration.isValid() || m_accessTokenExpiration <= now)) {
		const_cast<OAuth2Login*>(this)->refresh(false);
	}

	if (!m_accessToken.isEmpty()) {
		request->setRawHeader("Authorization", "Bearer " + m_accessToken.toUtf8());
	}
}
