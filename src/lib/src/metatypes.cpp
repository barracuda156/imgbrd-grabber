#include "metatypes.h"
#include <QList>
#include <QMetaType>
#include <QSharedPointer>
#include "downloader/image-save-result.h"
#include "models/image.h"
#include "models/page.h"
#include "models/page-api.h"
#include "models/site.h"
#include "tags/tag-api-base.h"


void registerMetaTypes()
{
	// Site::loggedIn(Site*, Site::LoginResult) — queued in pack-loader, batch-downloader
	qRegisterMetaType<Site*>("Site*");
	qRegisterMetaType<Site::LoginResult>("Site::LoginResult");

	// Page::finishedLoadingTags(Page*) — queued in downloader, search-cli-command
	qRegisterMetaType<Page*>("Page*");

	// TagApiBase::finishedLoading(TagApiBase*, TagApiBase::LoadResult) — queued in downloader, get-tags-cli-command
	qRegisterMetaType<TagApiBase*>("TagApiBase*");
	qRegisterMetaType<TagApiBase::LoadResult>("TagApiBase::LoadResult");

	// ImageDownloader::saved(QSharedPointer<Image>, QList<ImageSaveResult>) — queued in downloader, download-images-cli-command
	qRegisterMetaType<QSharedPointer<Image>>("QSharedPointer<Image>");
	qRegisterMetaType<QList<ImageSaveResult>>("QList<ImageSaveResult>");

	// Downloader::finishedImages(QList<QSharedPointer<Image>>) — queued via auto-connect across threads (Api moves Image objects between threads).
	// The registered name needs the space before the closing '>>' - Qt4's
	// normalized type names still use the pre-C++11 convention to avoid the
	// ">>" operator ambiguity, and the lookup is a plain string match.
	qRegisterMetaType<QList<QSharedPointer<Image>>>("QList<QSharedPointer<Image> >");

	// Not queued today, but these cross thread boundaries (Api moves Image
	// objects between threads), so an auto connection can become queued at
	// emission time.
	qRegisterMetaType<Image::LoadTagsResult>("Image::LoadTagsResult");
	qRegisterMetaType<PageApi::LoadResult>("PageApi::LoadResult");
}
