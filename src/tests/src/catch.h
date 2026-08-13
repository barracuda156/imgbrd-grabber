#include <QDateTime>
#include <QLatin1String>
#include <QSize>
#include <QString>
#include <QUrl>
#include <string>
// Both the vendored copy (its own CMakeLists.txt exports vendor/catch/src as
// an include dir, not .../catch2) and a system Catch2 (via find_package)
// expose catch2/ as the includable root - this works either way.
#include <catch2/catch_all.hpp>


namespace Catch
{
	template <>
	struct StringMaker<QLatin1String>
	{
		static std::string convert(QLatin1String const& value)
		{
			return QString("\"" + value + "\"").toStdString();
		}
	};

	template <>
	struct StringMaker<QString>
	{
		static std::string convert(QString const& value)
		{
			return ("\"" + value + "\"").toStdString();
		}
	};

	template <>
	struct StringMaker<QChar>
	{
		static std::string convert(QChar const& value)
		{
			return std::string(1, value.toLatin1());
		}
	};

	template <>
	struct StringMaker<QUrl>
	{
		static std::string convert(QUrl const &value)
		{
			// Qt4 has no toDisplayString(); toString() is equivalent minus password scrubbing, fine for assertion output
			return value.toString().toStdString();
		}
	};

	template <>
	struct StringMaker<QSize>
	{
		static std::string convert(QSize const &value)
		{
			if (!value.isValid()) {
				return "{invalid size}";
			}
			return QString("(%1 x %2)").arg(value.width()).arg(value.height()).toStdString();
		}
	};

	template <>
	struct StringMaker<QDateTime>
	{
		static std::string convert(QDateTime const &value)
		{
			if (!value.isValid()) {
				return "{invalid date}";
			}
			return value.toString(Qt::ISODate).toStdString();
		}
	};
}
