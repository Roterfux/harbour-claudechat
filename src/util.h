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

// One row of a message list. kind: "user", "assistant" (bubbles) or
// "tool", "result", "thinking", "note" (small rows, tap to expand: title is
// the one-line summary, detail the full text). links: [{ title, url }].
QVariantMap row(const QString &kind, const QString &text, const QString &title = QString(),
                const QString &detail = QString(), const QVariantList &links = QVariantList());

// Links in JSON-like data: every object with a "url" (and "title"), and
// every http(s) address in strings. Unique, at most "max".
QVariantList collectLinks(const QVariant &data, int max = 30);

// Shortened for a detail view (very long tool output).
QString clip(const QString &text, int max = 6000);

// Row of a file to download: kind "file", title the file name, detail the
// source for Downloads::fetch, text the content of an "inline:" file.
QVariantMap fileRow(const QString &name, const QString &source, const QString &content = QString());

// Addresses of files in text or JSON-like data (path ends in .pdf, .zip,
// .png, ...) as "url:" file rows, skipping sources in "seen".
void fileLinks(const QVariant &data, QVariantList &rows, QStringList &seen);

// File name for an artifact: title plus the extension of its type.
QString artifactFileName(const QString &title, const QString &type, const QString &language);

// First non-empty line, at most "max" characters.
QString firstLine(const QString &text, int max = 120);

}

#endif
