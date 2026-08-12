#ifndef METATYPES_H
#define METATYPES_H

// Registers the custom types carried by cross-thread / Qt::QueuedConnection
// signals. Qt5's PMF connect() registered these automatically at connect
// time; Qt4's string-based queued connects look argument types up by name at
// runtime and silently fail ("Cannot queue arguments of type ...") when one
// is missing. Must run once at startup, before any queued connect is made.
void registerMetaTypes();

#endif // METATYPES_H
