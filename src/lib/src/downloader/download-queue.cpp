#include "downloader/download-queue.h"
#include "concurrent-multi-queue.h"
#include "downloader/image-downloader.h"


DownloadQueue::DownloadQueue(int maxConcurrency, QObject *parent)
	: QObject(parent)
{
	m_queue = new ConcurrentMultiQueue(this);
	m_queue->setGlobalConcurrency(maxConcurrency);

	connect(m_queue, SIGNAL(dequeued(QVariant)), this, SLOT(dequeued(QVariant)));
	connect(m_queue, SIGNAL(finished()), this, SIGNAL(finished()));
}


void DownloadQueue::add(Queue queue, ImageDownloader *downloader)
{
	QVariant variant = QVariant::fromValue(downloader);
	m_queue->append(static_cast<int>(queue), variant);
}

void DownloadQueue::dequeued(const QVariant &item)
{
	ImageDownloader *downloader = item.value<ImageDownloader*>();
	connect(downloader, SIGNAL(saved(QSharedPointer<Image>,QList<ImageSaveResult>)), m_queue, SLOT(next()));
	connect(downloader, SIGNAL(saved(QSharedPointer<Image>,QList<ImageSaveResult>)), downloader, SLOT(deleteLater()));
	downloader->save();
}
