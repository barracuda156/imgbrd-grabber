#include "phonon-player.h"
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QSettings>
#include <QStyle>
#include <QTime>
#include <QToolButton>
#include <QVBoxLayout>
#include <phonon/audiooutput.h>
#include <phonon/mediaobject.h>
#include <phonon/mediasource.h>
#include <phonon/seekslider.h>
#include <phonon/videowidget.h>
#include <phonon/volumeslider.h>


PhononPlayer::PhononPlayer(QSettings *settings, QWidget *parent)
	: Player(parent), m_settings(settings)
{
	m_supportedFormats << "mp4" << "flv" << "webm";

	m_media = new Phonon::MediaObject(this);
	m_audio = new Phonon::AudioOutput(Phonon::VideoCategory, this);
	m_video = new Phonon::VideoWidget(this);
	Phonon::createPath(m_media, m_video);
	Phonon::createPath(m_media, m_audio);

	m_controls = new QWidget(this);
	m_buttonPlayPause = new QToolButton(m_controls);
	m_buttonPlayPause->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
	m_seekSlider = new Phonon::SeekSlider(m_media, m_controls);
	m_labelDuration = new QLabel(m_controls);
	m_volumeSlider = new Phonon::VolumeSlider(m_audio, m_controls);
	m_volumeSlider->setMaximumWidth(100);

	auto *controlsLayout = new QHBoxLayout(m_controls);
	controlsLayout->setContentsMargins(0, 0, 0, 0);
	controlsLayout->addWidget(m_buttonPlayPause);
	controlsLayout->addWidget(m_seekSlider, 1);
	controlsLayout->addWidget(m_labelDuration);
	controlsLayout->addWidget(m_volumeSlider);

	auto *layout = new QVBoxLayout(this);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->addWidget(m_video, 1);
	layout->addWidget(m_controls);

	connect(m_buttonPlayPause, SIGNAL(clicked()), this, SLOT(playPause()));

	if (m_settings->value("Viewer/showVideoPlayerControls", true).toBool()) {
		m_media->setTickInterval(50);
		connect(m_media, SIGNAL(tick(qint64)), this, SLOT(tick(qint64)));
		connect(m_media, SIGNAL(totalTimeChanged(qint64)), this, SLOT(totalTimeChanged(qint64)));
	} else {
		m_controls->hide();
	}

	connect(m_media, SIGNAL(aboutToFinish()), this, SLOT(loopQueue()));

	m_audio->setVolume(m_settings->value("Viewer/Video/Volume", 100).toInt() / 100.0);
}

PhononPlayer::~PhononPlayer()
{
	m_settings->setValue("Viewer/Video/Volume", int(m_audio->volume() * 100));
	unload();
}


bool PhononPlayer::supports(const QString &file)
{
	const QString ext = QFileInfo(file).suffix().toLower();
	return m_supportedFormats.contains(ext);
}

void PhononPlayer::load(const QString &file)
{
	m_media->clearQueue();
	m_media->setCurrentSource(Phonon::MediaSource(file));
	m_media->play();
}

void PhononPlayer::unload()
{
	m_media->stop();
	m_media->clearQueue();
	m_media->setCurrentSource(Phonon::MediaSource());
}

int PhononPlayer::duration()
{
	return qMax<qint64>(0, m_media->totalTime());
}


void PhononPlayer::playPause()
{
	if (m_media->state() == Phonon::PlayingState) {
		m_media->pause();
		m_buttonPlayPause->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
	} else {
		m_media->play();
		m_buttonPlayPause->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
	}
}

void PhononPlayer::loopQueue()
{
	m_media->enqueue(m_media->currentSource());
}

void PhononPlayer::tick(qint64 time)
{
	updateDurationLabel(time, m_media->totalTime());
}

void PhononPlayer::totalTimeChanged(qint64 time)
{
	updateDurationLabel(m_media->currentTime(), time);
}

void PhononPlayer::updateDurationLabel(qint64 pos, qint64 dur)
{
	if (dur < 0) {
		dur = 0;
	}

	int position = (pos + 10) / 1000;
	int duration = dur / 1000;

	const QTime currentTime((position / 3600) % 60, (position / 60) % 60, position % 60, pos % 1000);
	const QTime totalTime((duration / 3600) % 60, (duration / 60) % 60, duration % 60, dur % 1000);

	QString format = "mm:ss.zzz";
	if (duration > 60) {
		format = "mm:ss";
	}
	if (duration > 3600) {
		format = "hh:mm:ss";
	}

	const QString tStr = currentTime.toString(format) + " / " + totalTime.toString(format);
	m_labelDuration->setText(tStr);
}
