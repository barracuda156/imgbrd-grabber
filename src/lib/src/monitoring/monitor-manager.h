#ifndef MONITOR_MANAGER_H
#define MONITOR_MANAGER_H

#include <QList>
#include <QObject>
#include <QString>


class Monitor;
class Profile;

class MonitorManager : public QObject
{
	Q_OBJECT

	public:
		MonitorManager(QString file, Profile *profile);
		// Declared here but defined in the .cpp (where monitor.h is
		// included) rather than left implicit: Qt4's QList<T> needs T
		// complete for its destructor (QTypeInfo<T>::isLarge), and an
		// implicit ~MonitorManager() gets instantiated wherever this
		// header is included on its own - e.g. moc_monitor-manager.cxx -
		// where Monitor is still just forward-declared.
		~MonitorManager() override;
		void add(const Monitor &monitor, int index = -1);
		int remove(const Monitor &monitor);
		QList<Monitor> &monitors();

		void load();
		void save() const;

	signals:
		void changed();
		void inserted(int index);
		void removed(int index);

	private:
		QString m_file;
		Profile *m_profile;
		QList<Monitor> m_monitors;
};

#endif // MONITOR_MANAGER_H
