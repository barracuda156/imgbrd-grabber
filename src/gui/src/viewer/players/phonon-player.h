#ifndef PHONON_PLAYER_H
#define PHONON_PLAYER_H

#include "player.h"
#include <QString>
#include <QStringList>


namespace Phonon
{
	class AudioOutput;
	class MediaObject;
	class SeekSlider;
	class VideoWidget;
	class VolumeSlider;
}

class QLabel;
class QSettings;
class QToolButton;

class PhononPlayer : public Player
{
	Q_OBJECT

	public:
		explicit PhononPlayer(QSettings *settings, QWidget *parent = nullptr);
		~PhononPlayer() override;

		bool supports(const QString &file) override;
		void load(const QString &file) override;
		void unload() override;
		int duration() override;

	protected slots:
		void playPause();
		void tick(qint64 time);
		void totalTimeChanged(qint64 time);
		void loopQueue();

	private:
		void updateDurationLabel(qint64 pos, qint64 dur);


		Phonon::MediaObject *m_media;
		Phonon::AudioOutput *m_audio;
		Phonon::VideoWidget *m_video;
		Phonon::SeekSlider *m_seekSlider;
		Phonon::VolumeSlider *m_volumeSlider;
		QLabel *m_labelDuration;
		QToolButton *m_buttonPlayPause;
		QWidget *m_controls;
		QSettings *m_settings;
		QStringList m_supportedFormats;
};

#endif // PHONON_PLAYER_H
