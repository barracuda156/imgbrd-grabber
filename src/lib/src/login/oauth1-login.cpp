#include "login/oauth1-login.h"
#include <QDateTime>
#include <QDesktopServices>
#include <QNetworkRequest>
#include <QUrl>
#include "auth/oauth1-auth.h"
#include "logger.h"
#include "login/oauth-callback-server.h"
#include "login/oauth1-signature.h"
#include "mixed-settings.h"
#include "models/site.h"
#include "network/network-manager.h"
#include "network/network-reply.h"


using QStrP = QPair<QString, QString>;

static QString paramValue(const OAuth1Signature::Params &params, const QString &key)
{
	for (const QStrP &param : params) {
		if (param.first == key) {
			return param.second;
		}
	}
	return QString();
}


OAuth1Login::OAuth1Login(OAuth1Auth *auth, Site *site, NetworkManager *manager, MixedSettings *settings)
	: m_auth(auth), m_site(site), m_manager(manager), m_settings(settings)
{}

bool OAuth1Login::isTestable() const
{
	return !m_auth->temporaryCredentialsUrl().isEmpty()
		&& !m_auth->authorizationUrl().isEmpty()
		&& !m_auth->tokenCredentialsUrl().isEmpty();
}

QByteArray OAuth1Login::authorizationHeaderFor(const QByteArray &httpMethod, const QUrl &url, const QList<QStrP> &extraParams, const QString &token, const QString &tokenSecret) const
{
	const bool plainText = m_auth->signatureMethod() == QLatin1String("plaintext");

	OAuth1Signature::Params params;
	params.append(QStrP("oauth_consumer_key", m_settings->value("auth/consumerKey").toString()));
	if (!token.isEmpty()) {
		params.append(QStrP("oauth_token", token));
	}
	params.append(QStrP("oauth_signature_method", plainText ? "PLAINTEXT" : "HMAC-SHA1"));
	params.append(QStrP("oauth_timestamp", QString::number(QDateTime::currentDateTimeUtc().toTime_t())));
	params.append(QStrP("oauth_nonce", OAuth1Signature::nonce()));
	params.append(QStrP("oauth_version", "1.0"));
	params.append(extraParams);

	const QString consumerSecret = m_settings->value("auth/consumerSecret").toString();
	const QByteArray signature = OAuth1Signature::signature(plainText ? OAuth1Signature::PlainText : OAuth1Signature::HmacSha1, httpMethod, url, params, consumerSecret, tokenSecret);
	params.append(QStrP("oauth_signature", QString::fromLatin1(signature)));

	return OAuth1Signature::authorizationHeader(params);
}

void OAuth1Login::login()
{
	// Start a local server to receive the browser redirect
	if (m_callbackServer == nullptr) {
		m_callbackServer = new OAuthCallbackServer(58923, QStringLiteral("callback"), this);
		connect(m_callbackServer, SIGNAL(callbackReceived(QVariantMap)), this, SLOT(authorizationCallbackReceived(QVariantMap)));
	}

	// Ensure the local HTTP server could be started properly
	if (!m_callbackServer->isListening()) {
		log(QStringLiteral("[%1] OAuth1 HTTP handler not started").arg(m_site->url()), Logger::Error);
		emit loggedIn(Result::Failure);

		m_callbackServer->deleteLater();
		m_callbackServer = nullptr;
		return;
	}
	log(QStringLiteral("[%1] OAuth1 HTTP handler listening on port %2, with callback `%3`").arg(m_site->url(), QString::number(m_callbackServer->serverPort()), m_callbackServer->callbackUrl()), Logger::Info);

	// RFC 5849 section 2.1 - ask for temporary credentials
	const QUrl url = m_site->fixUrl(m_auth->temporaryCredentialsUrl());
	QNetworkRequest request(url);
	m_site->setRequestHeaders(request);
	QList<QStrP> extra;
	extra.append(QStrP("oauth_callback", m_callbackServer->callbackUrl()));
	request.setRawHeader("Authorization", authorizationHeaderFor("POST", url, extra, QString(), QString()));

	m_temporaryCredentialsReply = m_manager->post(request, QByteArray());
	connect(m_temporaryCredentialsReply, SIGNAL(finished()), this, SLOT(temporaryCredentialsFinished()));
}

void OAuth1Login::temporaryCredentialsFinished()
{
	const QByteArray response = m_temporaryCredentialsReply->readAll();
	m_temporaryCredentialsReply->deleteLater();
	m_temporaryCredentialsReply = nullptr;

	const OAuth1Signature::Params credentials = OAuth1Signature::parseFormUrlEncoded(response);
	m_temporaryToken = paramValue(credentials, "oauth_token");
	m_temporaryTokenSecret = paramValue(credentials, "oauth_token_secret");
	if (m_temporaryToken.isEmpty() || m_temporaryTokenSecret.isEmpty()) {
		log(QStringLiteral("[%1] OAuth1 temporary credentials request failed: %2").arg(m_site->url(), QString::fromUtf8(response.left(200))), Logger::Warning);
		emit loggedIn(Result::Failure);
		return;
	}

	// RFC 5849 requires oauth_callback_confirmed=true; pre-1.0a servers don't send it, so only log its absence
	if (paramValue(credentials, "oauth_callback_confirmed") != QLatin1String("true")) {
		log(QStringLiteral("[%1] OAuth1 server did not confirm the callback").arg(m_site->url()), Logger::Info);
	}

	// RFC 5849 section 2.2 - send the user to the authorization page
	QUrl authorizeUrl = m_site->fixUrl(m_auth->authorizationUrl());
	authorizeUrl.addQueryItem("oauth_token", m_temporaryToken);
	log(QStringLiteral("[%1] Login with OAuth1 via browser `%2`").arg(m_site->url(), authorizeUrl.toString()), Logger::Info);
	QDesktopServices::openUrl(authorizeUrl);
}

void OAuth1Login::authorizationCallbackReceived(const QVariantMap &values)
{
	if (m_callbackServer == nullptr) {
		return;
	}
	m_callbackServer->close();
	m_callbackServer->deleteLater();
	m_callbackServer = nullptr;

	const QString token = values.value("oauth_token").toString();
	const QString verifier = values.value("oauth_verifier").toString();
	if (verifier.isEmpty()) {
		log(QStringLiteral("[%1] OAuth1 callback did not contain a verifier").arg(m_site->url()), Logger::Warning);
		emit loggedIn(Result::Failure);
		return;
	}
	if (!token.isEmpty() && token != m_temporaryToken) {
		log(QStringLiteral("[%1] OAuth1 callback token does not match the temporary token").arg(m_site->url()), Logger::Warning);
		emit loggedIn(Result::Failure);
		return;
	}

	// RFC 5849 section 2.3 - exchange the temporary credentials for token credentials
	const QUrl url = m_site->fixUrl(m_auth->tokenCredentialsUrl());
	QNetworkRequest request(url);
	m_site->setRequestHeaders(request);
	QList<QStrP> extra;
	extra.append(QStrP("oauth_verifier", verifier));
	request.setRawHeader("Authorization", authorizationHeaderFor("POST", url, extra, m_temporaryToken, m_temporaryTokenSecret));

	m_tokenCredentialsReply = m_manager->post(request, QByteArray());
	connect(m_tokenCredentialsReply, SIGNAL(finished()), this, SLOT(tokenCredentialsFinished()));
}

void OAuth1Login::tokenCredentialsFinished()
{
	const QByteArray response = m_tokenCredentialsReply->readAll();
	m_tokenCredentialsReply->deleteLater();
	m_tokenCredentialsReply = nullptr;

	const OAuth1Signature::Params credentials = OAuth1Signature::parseFormUrlEncoded(response);
	const QString accessToken = paramValue(credentials, "oauth_token");
	const QString accessTokenSecret = paramValue(credentials, "oauth_token_secret");
	if (accessToken.isEmpty() || accessTokenSecret.isEmpty()) {
		log(QStringLiteral("[%1] OAuth1 token credentials request failed: %2").arg(m_site->url(), QString::fromUtf8(response.left(200))), Logger::Warning);
		emit loggedIn(Result::Failure);
		return;
	}

	m_settings->setValue("auth/accessToken", accessToken);
	m_settings->setValue("auth/accessTokenSecret", accessTokenSecret);
	emit loggedIn(Result::Success);
}

void OAuth1Login::complementRequest(QNetworkRequest *request) const
{
	const QString accessToken = m_settings->value("auth/accessToken").toString();
	const QString accessTokenSecret = m_settings->value("auth/accessTokenSecret").toString();
	request->setRawHeader("Authorization", authorizationHeaderFor("GET", request->url(), QList<QStrP>(), accessToken, accessTokenSecret));
}
