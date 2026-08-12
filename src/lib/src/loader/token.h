#ifndef TOKEN_H
#define TOKEN_H

#include <QMap>
#include <QString>
#include <QVariant>
#include <functional>


class Token
{
	public:
		Token() = default;
		explicit Token(const QVariant &value, const QVariant &def = QVariant());
		explicit Token(QVariant value, QString whatToDoDefault, QString emptyDefault, QString multipleDefault);
		explicit Token(std::function<QVariant()> func, bool cacheResult = true);

		QVariant value() const;
		QString toString() const;

		const QString &whatToDoDefault() const;
		const QString &emptyDefault() const;
		const QString &multipleDefault() const;

		template <typename T>
		T value() const
		{
			return value().value<T>();
		}

	private:
		mutable QVariant m_value;
		QString m_whatToDoDefault;
		QString m_emptyDefault;
		QString m_multipleDefault;
		std::function<QVariant()> m_func = nullptr;
		bool m_cacheResult = false;
};

bool operator==(const Token &lhs, const Token &rhs);
bool operator!=(const Token &lhs, const Token &rhs);

Q_DECLARE_METATYPE(Token)

// Qt4 has no automatic container metatype declaration (Qt 5.5's
// Q_DECLARE_METATYPE_TEMPLATE_2ARG), so the token map used with
// QVariant::fromValue needs an explicit one (through a typedef, since the
// macro can't take a bare template with a comma).
typedef QMap<QString, Token> TokenMap;
Q_DECLARE_METATYPE(TokenMap)

#endif // TOKEN_H
