#ifndef OAUTH_CALLBACK_SERVER_H
#define OAUTH_CALLBACK_SERVER_H

#include <QByteArray>
#include <QMap>
#include <QString>
#include <QTcpServer>
#include <QVariant>


class QTcpSocket;

/**
 * Minimal loopback HTTP server receiving the browser redirect at the end of an
 * OAuth login flow (stands in for QtNetworkAuth's QOAuthHttpServerReplyHandler,
 * which does not exist for Qt4). Listens on 127.0.0.1, answers the redirect
 * with a small "you can close this window" page, and emits the redirect's
 * query parameters.
 */
class OAuthCallbackServer : public QTcpServer
{
	Q_OBJECT

	public:
		explicit OAuthCallbackServer(quint16 port, const QString &callbackPath = QString(), QObject *parent = nullptr);
		QString callbackUrl() const;

	signals:
		void callbackReceived(const QVariantMap &values);

	protected slots:
		void handleNewConnection();
		void handleReadyRead();
		void handleDisconnected();

	private:
		QString m_callbackPath;
		QMap<QTcpSocket *, QByteArray> m_buffers;
};

#endif // OAUTH_CALLBACK_SERVER_H
