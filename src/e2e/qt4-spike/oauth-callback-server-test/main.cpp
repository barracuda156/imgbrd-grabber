#include <QCoreApplication>
#include <QTcpSocket>
#include <QElapsedTimer>
#include <QTimer>
#include <QVariantMap>
#include <cstdio>
#include "login/oauth-callback-server.h"

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { ++failures; printf("FAIL: %s\n", msg); } else { printf("ok: %s\n", msg); } } while (0)

class Harness : public QObject
{
	Q_OBJECT
	public:
		OAuthCallbackServer *server = nullptr;
		QVariantMap received;
		int signalCount = 0;
		QByteArray response404;
		QByteArray response200;

	public slots:
		void onCallback(const QVariantMap &values)
		{
			++signalCount;
			received = values;
			// Mimic the login classes exactly: tear the server down from inside the signal
			server->close();
			server->deleteLater();
		}
};

#include "main.moc"

static QByteArray talk(quint16 port, const QByteArray &request)
{
	QTcpSocket sock;
	sock.connectToHost("127.0.0.1", port);
	QElapsedTimer t;
	t.start();
	while (sock.state() != QAbstractSocket::ConnectedState && t.elapsed() < 3000) {
		QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
	}
	if (sock.state() != QAbstractSocket::ConnectedState) return "CONNECT-FAILED";
	sock.write(request);
	QByteArray resp;
	while (t.elapsed() < 3000) {
		QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
		resp += sock.readAll();
		if (sock.state() == QAbstractSocket::UnconnectedState) {
			resp += sock.readAll();
			break;
		}
	}
	return resp;
}

int main(int argc, char *argv[])
{
	QCoreApplication app(argc, argv);
	Harness h;
	h.server = new OAuthCallbackServer(58923, QStringLiteral("callback"));
	QObject::connect(h.server, SIGNAL(callbackReceived(QVariantMap)), &h, SLOT(onCallback(QVariantMap)));

	CHECK(h.server->isListening(), "server listens on 58923");
	CHECK(h.server->callbackUrl() == QString("http://127.0.0.1:58923/callback"), "callbackUrl format");

	// Port collision: a second server on the same port must report not-listening
	OAuthCallbackServer clash(58923, QStringLiteral("callback"));
	CHECK(!clash.isListening(), "second server on same port reports not listening");

	// Stray request: 404, no signal (processed when the event loop spins during the next talk())
	h.response404 = talk(58923, "GET /favicon.ico HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");

	// Real callback: percent-decoding, '+' as space, server torn down from inside the handler
	h.response200 = talk(58923, "GET /callback?oauth_token=abc&oauth_verifier=x%20y&state=a+b HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");

	QTimer::singleShot(200, &app, SLOT(quit()));
	app.exec();

	CHECK(h.response404.startsWith("HTTP/1.1 404"), "stray path gets 404");
	CHECK(h.signalCount == 1, "exactly one callbackReceived");
	CHECK(h.received.value("oauth_token").toString() == "abc", "token decoded");
	CHECK(h.received.value("oauth_verifier").toString() == "x y", "percent-decoding");
	CHECK(h.received.value("state").toString() == "a b", "plus-as-space");
	CHECK(h.response200.startsWith("HTTP/1.1 200"), "callback gets 200");
	CHECK(h.response200.contains("close this window"), "response body arrives despite immediate deleteLater");

	printf(failures ? "FAILURES: %d\n" : "ALL PASSED\n", failures);
	return failures;
}
