#ifndef HISTORY_KEY_H
#define HISTORY_KEY_H

#include <QList>
#include "models/search-query/search-query.h"


class Site;

struct HistoryKey
{
	SearchQuery query;
	QList<Site*> sites;
};


inline bool operator==(const HistoryKey &lhs, const HistoryKey &rhs)
{
	return lhs.query == rhs.query && lhs.sites == rhs.sites;
}

inline uint qHash(const HistoryKey &key, uint seed = 0)
{
	// FIXME(Bionus): use key.query and implement qHash on SearchQuery
	// qHashMulti (Qt 5.15) isn't available under Qt4; combine manually with
	// the same XOR/golden-ratio-constant scheme Qt5/6's QHashCombine uses,
	// hashing each element via Qt4's own scalar/QString qHash overloads.
	uint h = seed;
	for (const QString &tag : key.query.tags) {
		h ^= qHash(tag) + 0x9e3779b9 + (h << 6) + (h >> 2);
	}
	for (const Site *site : key.sites) {
		h ^= qHash(reinterpret_cast<quintptr>(site)) + 0x9e3779b9 + (h << 6) + (h >> 2);
	}
	return h;
}

#endif // HISTORY_KEY_H
