#include "functor-slot.h"

#include <QTimer>


class FunctorSlotVoid : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotVoid(QObject *parent, std::function<void()> fn, bool oneShot = false)
			: QObject(parent), m_fn(std::move(fn)), m_oneShot(oneShot) {}
	public slots:
		void invoke()
		{
			m_fn();
			if (m_oneShot) {
				deleteLater();
			}
		}
	private:
		std::function<void()> m_fn;
		bool m_oneShot;
};

class FunctorSlotBool : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotBool(QObject *parent, std::function<void(bool)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(bool value) { m_fn(value); }
	private:
		std::function<void(bool)> m_fn;
};

class FunctorSlotBoolBool : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotBoolBool(QObject *parent, std::function<void(bool, bool)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(bool v1, bool v2) { m_fn(v1, v2); }
	private:
		std::function<void(bool, bool)> m_fn;
};

class FunctorSlotInt : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotInt(QObject *parent, std::function<void(int)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(int value) { m_fn(value); }
	private:
		std::function<void(int)> m_fn;
};

class FunctorSlotString : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotString(QObject *parent, std::function<void(const QString &)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(const QString &value) { m_fn(value); }
	private:
		std::function<void(const QString &)> m_fn;
};

class FunctorSlotProgress : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotProgress(QObject *parent, std::function<void(qint64, qint64)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(qint64 v1, qint64 v2) { m_fn(v1, v2); }
	private:
		std::function<void(qint64, qint64)> m_fn;
};

class FunctorSlotRowsInserted : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotRowsInserted(QObject *parent, std::function<void(const QModelIndex &, int, int)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(const QModelIndex &parentIndex, int first, int last) { m_fn(parentIndex, first, last); }
	private:
		std::function<void(const QModelIndex &, int, int)> m_fn;
};

class FunctorSlotVariantMap : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotVariantMap(QObject *parent, std::function<void(const QVariantMap &)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(const QVariantMap &value) { m_fn(value); }
	private:
		std::function<void(const QVariantMap &)> m_fn;
};

class FunctorSlotVariant : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotVariant(QObject *parent, std::function<void(const QVariant &)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(const QVariant &value) { m_fn(value); }
	private:
		std::function<void(const QVariant &)> m_fn;
};

class FunctorSlotLoadTags : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotLoadTags(QObject *parent, std::function<void(Image::LoadTagsResult)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(Image::LoadTagsResult result) { m_fn(result); }
	private:
		std::function<void(Image::LoadTagsResult)> m_fn;
};

class FunctorSlotImageProgress : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotImageProgress(QObject *parent, std::function<void(QSharedPointer<Image>, qint64, qint64)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(QSharedPointer<Image> img, qint64 v1, qint64 v2) { m_fn(img, v1, v2); }
	private:
		std::function<void(QSharedPointer<Image>, qint64, qint64)> m_fn;
};

class FunctorSlotMonitorNotify : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotMonitorNotify(QObject *parent, std::function<void(const Monitor &, const QString &)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(const Monitor &monitor, const QString &message) { m_fn(monitor, message); }
	private:
		std::function<void(const Monitor &, const QString &)> m_fn;
};

class FunctorSlotSourcePtr : public QObject
{
	Q_OBJECT
	public:
		FunctorSlotSourcePtr(QObject *parent, std::function<void(Source *)> fn)
			: QObject(parent), m_fn(std::move(fn)) {}
	public slots:
		void invoke(Source *source) { m_fn(source); }
	private:
		std::function<void(Source *)> m_fn;
};


QObject *connectFunctor(QObject *sender, const char *signal, QObject *context, std::function<void()> fn)
{
	auto *slot = new FunctorSlotVoid(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke()));
	return slot;
}

QObject *connectFunctorBool(QObject *sender, const char *signal, QObject *context, std::function<void(bool)> fn)
{
	auto *slot = new FunctorSlotBool(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(bool)));
	return slot;
}

QObject *connectFunctorBoolBool(QObject *sender, const char *signal, QObject *context, std::function<void(bool, bool)> fn)
{
	auto *slot = new FunctorSlotBoolBool(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(bool,bool)));
	return slot;
}

QObject *connectFunctorInt(QObject *sender, const char *signal, QObject *context, std::function<void(int)> fn)
{
	auto *slot = new FunctorSlotInt(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(int)));
	return slot;
}

QObject *connectFunctorString(QObject *sender, const char *signal, QObject *context, std::function<void(const QString &)> fn)
{
	auto *slot = new FunctorSlotString(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(QString)));
	return slot;
}

QObject *connectFunctorProgress(QObject *sender, const char *signal, QObject *context, std::function<void(qint64, qint64)> fn)
{
	auto *slot = new FunctorSlotProgress(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(qint64,qint64)));
	return slot;
}

QObject *connectFunctorRowsInserted(QObject *sender, const char *signal, QObject *context, std::function<void(const QModelIndex &, int, int)> fn)
{
	auto *slot = new FunctorSlotRowsInserted(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(QModelIndex,int,int)));
	return slot;
}

QObject *connectFunctorVariantMap(QObject *sender, const char *signal, QObject *context, std::function<void(const QVariantMap &)> fn)
{
	auto *slot = new FunctorSlotVariantMap(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(QVariantMap)));
	return slot;
}

QObject *connectFunctorVariant(QObject *sender, const char *signal, QObject *context, std::function<void(const QVariant &)> fn)
{
	auto *slot = new FunctorSlotVariant(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(QVariant)));
	return slot;
}

QObject *connectFunctorLoadTags(QObject *sender, const char *signal, QObject *context, std::function<void(Image::LoadTagsResult)> fn)
{
	auto *slot = new FunctorSlotLoadTags(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(Image::LoadTagsResult)));
	return slot;
}

QObject *connectFunctorImageProgress(QObject *sender, const char *signal, QObject *context, std::function<void(QSharedPointer<Image>, qint64, qint64)> fn)
{
	auto *slot = new FunctorSlotImageProgress(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(QSharedPointer<Image>,qint64,qint64)));
	return slot;
}

QObject *connectFunctorMonitorNotify(QObject *sender, const char *signal, QObject *context, std::function<void(const Monitor &, const QString &)> fn)
{
	auto *slot = new FunctorSlotMonitorNotify(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(Monitor,QString)));
	return slot;
}

QObject *connectFunctorSourcePtr(QObject *sender, const char *signal, QObject *context, std::function<void(Source *)> fn)
{
	auto *slot = new FunctorSlotSourcePtr(context, std::move(fn));
	QObject::connect(sender, signal, slot, SLOT(invoke(Source*)));
	return slot;
}

void singleShotFunctor(int msec, QObject *context, std::function<void()> fn)
{
	auto *slot = new FunctorSlotVoid(context, std::move(fn), true);
	QTimer::singleShot(msec, slot, SLOT(invoke()));
}

#include "functor-slot.moc"
