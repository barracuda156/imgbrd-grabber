#include "login/oauth-callback-server.h"
#include <QTcpSocket>
#include "login/oauth1-signature.h"


OAuthCallbackServer::OAuthCallbackServer(quint16 port, const QString &callbackPath, QObject *parent)
	: QTcpServer(parent)
{
	m_callbackPath = callbackPath.startsWith('/') ? callbackPath : '/' + callbackPath;
	connect(this, SIGNAL(newConnection()), this, SLOT(handleNewConnection()));
	listen(QHostAddress::LocalHost, port);
}

QString OAuthCallbackServer::callbackUrl() const
{
	return "http://127.0.0.1:" + QString::number(serverPort()) + m_callbackPath;
}

void OAuthCallbackServer::handleNewConnection()
{
	while (hasPendingConnections()) {
		QTcpSocket *socket = nextPendingConnection();
		connect(socket, SIGNAL(readyRead()), this, SLOT(handleReadyRead()));
		connect(socket, SIGNAL(disconnected()), this, SLOT(handleDisconnected()));
	}
}

void OAuthCallbackServer::handleDisconnected()
{
	auto *socket = qobject_cast<QTcpSocket *>(sender());
	if (socket != nullptr) {
		m_buffers.remove(socket);
		socket->deleteLater();
	}
}

static void writeResponse(QTcpSocket *socket, const QByteArray &status, const QByteArray &body)
{
	socket->write("HTTP/1.1 " + status + "\r\n"
		"Content-Type: text/html; charset=utf-8\r\n"
		"Content-Length: " + QByteArray::number(body.length()) + "\r\n"
		"Connection: close\r\n"
		"\r\n" + body);
	// Push the response to the kernel now: the callbackReceived handler is free
	// to deleteLater() this server (and with it this socket) before the event
	// loop would otherwise flush the write buffer
	socket->flush();
	socket->disconnectFromHost();
}

void OAuthCallbackServer::handleReadyRead()
{
	auto *socket = qobject_cast<QTcpSocket *>(sender());
	if (socket == nullptr) {
		return;
	}

	QByteArray &buffer = m_buffers[socket];
	buffer += socket->readAll();

	// Wait for the full header block; the query parameters arrive in the request line so any body is irrelevant
	if (!buffer.contains("\r\n\r\n")) {
		if (buffer.length() > 16 * 1024) {
			writeResponse(socket, "413 Request Entity Too Large", "<html><body>Request too large</body></html>");
		}
		return;
	}

	const QList<QByteArray> requestLine = buffer.left(buffer.indexOf("\r\n")).split(' ');
	const QByteArray target = requestLine.count() >= 2 ? requestLine.at(1) : QByteArray();
	const int querySeparator = target.indexOf('?');
	const QByteArray path = querySeparator >= 0 ? target.left(querySeparator) : target;
	const QByteArray query = querySeparator >= 0 ? target.mid(querySeparator + 1) : QByteArray();

	// Stray requests (favicon lookups and the like)
	if (QString::fromUtf8(path) != m_callbackPath || query.isEmpty()) {
		writeResponse(socket, "404 Not Found", "<html><body>Not found</body></html>");
		return;
	}

	QVariantMap values;
	const OAuth1Signature::Params params = OAuth1Signature::parseFormUrlEncoded(query);
	for (const QPair<QString, QString> &param : params) {
		values.insert(param.first, param.second);
	}

	writeResponse(socket, "200 OK", "<html><head><title>Grabber</title></head><body>Login callback received. You may close this window and return to the application.</body></html>");
	emit callbackReceived(values);
}
