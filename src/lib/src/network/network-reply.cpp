#include "network-reply.h"
#include <utility>
#include "custom-network-access-manager.h"


NetworkReply::NetworkReply(QNetworkRequest request, CustomNetworkAccessManager *manager, QObject *parent)
	: QObject(parent), m_request(std::move(request)), m_manager(manager)
{
	init();
}

NetworkReply::NetworkReply(QNetworkRequest request, QByteArray data, CustomNetworkAccessManager *manager, QObject *parent)
	: QObject(parent), m_request(std::move(request)), m_data(std::move(data)), m_manager(manager), m_post(true)
{
	init();
}

NetworkReply::~NetworkReply()
{
	abort();

	if (m_reply != nullptr) {
		m_reply->deleteLater();
		m_reply = nullptr;
	}
}


void NetworkReply::init()
{
	timer.setSingleShot(true);
	connect(&timer, SIGNAL(timeout()), this, SLOT(startNow()));
}


QUrl NetworkReply::url() const
{
	if (m_reply != nullptr) {
		return m_reply->url();
	}
	return m_request.url();
}

QVariant NetworkReply::attribute(QNetworkRequest::Attribute code) const
{
	if (m_reply != nullptr) {
		return m_reply->attribute(code);
	}
	return QVariant();
}

QByteArray NetworkReply::readAll()
{
	if (m_reply != nullptr) {
		return m_reply->readAll();
	}
	return {};
}

qint64 NetworkReply::bytesAvailable() const
{
	if (m_reply != nullptr) {
		return m_reply->bytesAvailable();
	}
	return 0;
}

QNetworkReply::NetworkError NetworkReply::error() const
{
	if (m_reply != nullptr) {
		return m_reply->error();
	}
	if (m_aborted) {
		return QNetworkReply::NetworkError::OperationCanceledError;
	}
	return QNetworkReply::NetworkError::NoError;
}

QString NetworkReply::errorString() const
{
	if (m_reply != nullptr) {
		return m_reply->errorString();
	}
	return QString();
}

QNetworkReply *NetworkReply::networkReply() const
{
	return m_reply;
}

QByteArray NetworkReply::rawHeader(const QByteArray &headerName) const
{
	if (m_reply != nullptr) {
		return m_reply->rawHeader(headerName);
	}
	return {};
}


bool NetworkReply::isRunning() const
{
	// A reply that hasn't been actually started or aborted yet is considered as running
	if (!m_started && !m_aborted) {
		return true;
	}

	return m_reply != nullptr && m_reply->isRunning();
}


void NetworkReply::start(int msDelay)
{
	if (m_started) {
		return;
	}
	if (m_aborted) {
		m_aborted = false;
		return;
	}
	m_started = true;

	timer.setInterval(msDelay);
	timer.start();
}

void NetworkReply::startNow()
{
	if (m_post) {
		m_reply = m_manager->post(m_request, m_data);
	} else {
		m_reply = m_manager->get(m_request);
	}

	connect(m_reply, SIGNAL(readyRead()), this, SIGNAL(readyRead()));
	connect(m_reply, SIGNAL(downloadProgress(qint64,qint64)), this, SIGNAL(downloadProgress(qint64,qint64)));
	// QT4-TODO: QNetworkReply::redirected does not exist in Qt4 (added in Qt 5.6); no equivalent signal available
	connect(m_reply, &QNetworkReply::redirected, this, &NetworkReply::redirected);
	connect(m_reply, SIGNAL(finished()), this, SIGNAL(finished()));

	m_reply->setParent(this);
}

void NetworkReply::abort()
{
	// Do nothing if we are already aborted or already running
	if (m_aborted || (m_reply != nullptr && !m_reply->isRunning())) {
		return;
	}

	m_aborted = true;
	if (m_reply != nullptr) {
		m_reply->abort();
	} else {
		emit finished();
	}
	if (timer.isActive()) {
		timer.stop();
	}
}
