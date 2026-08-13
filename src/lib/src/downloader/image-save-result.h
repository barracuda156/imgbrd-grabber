#ifndef IMAGE_SAVE_RESULT_H
#define IMAGE_SAVE_RESULT_H

#include <QList>
#include <QMetaType>
#include <QString>
#include "models/image.h"


struct ImageSaveResult
{
	QString path;
	Image::Size size;
	Image::SaveResult result;
};

bool operator==(const ImageSaveResult &lhs, const ImageSaveResult &rhs);
bool operator!=(const ImageSaveResult &lhs, const ImageSaveResult &rhs);

Q_DECLARE_METATYPE(ImageSaveResult)
Q_DECLARE_METATYPE(QList<ImageSaveResult>)

#endif // IMAGE_SAVE_RESULT_H
