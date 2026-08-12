#ifndef OAUTH1_LOGIN_H
#define OAUTH1_LOGIN_H

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>
#include <QVariant>
#include "login/login.h"


class MixedSettings;
class NetworkManager;
class NetworkReply;
class OAuth1Auth;
class OAuthCallbackServer;
class QUrl;
class Site;

/**
 * Three-legged OAuth 1.0 login (RFC 5849 sections 2.1 to 2.3), hand-rolled
 * over NetworkManager and OAuth1Signature since Qt4 has no QtNetworkAuth.
 */
class OAuth1Login : public Login
{
	Q_OBJECT

	public:
		explicit OAuth1Login(OAuth1Auth *auth, Site *site, NetworkManager *manager, MixedSettings *settings);
		bool isTestable() const override;
		void complementRequest(QNetworkRequest *request) const override;

	public slots:
		void login() override;

	protected slots:
		void temporaryCredentialsFinished();
		void authorizationCallbackReceived(const QVariantMap &values);
		void tokenCredentialsFinished();

	protected:
		QByteArray authorizationHeaderFor(const QByteArray &httpMethod, const QUrl &url, const QList<QPair<QString, QString>> &extraParams, const QString &token, const QString &tokenSecret) const;

	private:
		OAuth1Auth *m_auth;
		Site *m_site;
		NetworkManager *m_manager;
		MixedSettings *m_settings;

		OAuthCallbackServer *m_callbackServer = nullptr;
		NetworkReply *m_temporaryCredentialsReply = nullptr;
		NetworkReply *m_tokenCredentialsReply = nullptr;
		QString m_temporaryToken;
		QString m_temporaryTokenSecret;
};

#endif // OAUTH1_LOGIN_H
