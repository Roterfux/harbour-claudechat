#ifndef UTIL_H
#define UTIL_H

#include <QString>
#include <QVariant>

// Small helpers shared by the clients: ids, file paths, the disk cache.
namespace Util {

QString newUuid();

// Local path of a picker result ("file:///..." or a plain path).
QString localPath(const QString &fileOrUrl);

// Saved copies of lists, chats and session events, so the app shows the
// last known state at once. Lives in the cache dir, removed on log out.
QVariant readCache(const QString &name);
void writeCache(const QString &name, const QVariant &data);
void clearCache();

// Newest first by "updatedAt" (ISO 8601 times compare as text).
void sortByUpdated(QVariantList &list);

}

#endif
