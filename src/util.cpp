#include "util.h"

#include <algorithm>

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

namespace {

QString cacheDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/chats");
}

QString cacheFile(const QString &name)
{
    QString safe = name;
    safe.replace(QLatin1Char('/'), QLatin1Char('_'));
    return cacheDir() + QLatin1Char('/') + safe + QStringLiteral(".json");
}

} // namespace

namespace Util {

QString newUuid()
{
    const QString s = QUuid::createUuid().toString();
    return s.mid(1, s.length() - 2);
}

QString localPath(const QString &fileOrUrl)
{
    if (fileOrUrl.startsWith(QLatin1String("file://")))
        return QUrl(fileOrUrl).toLocalFile();
    return fileOrUrl;
}

QVariant readCache(const QString &name)
{
    QFile f(cacheFile(name));
    if (!f.open(QIODevice::ReadOnly))
        return QVariant();
    return QJsonDocument::fromJson(f.readAll()).toVariant();
}

void writeCache(const QString &name, const QVariant &data)
{
    QDir().mkpath(cacheDir());
    QFile f(cacheFile(name));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument::fromVariant(data).toJson(QJsonDocument::Compact));
        f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }
}

void clearCache()
{
    QDir(cacheDir()).removeRecursively();
}

void sortByUpdated(QVariantList &list)
{
    std::stable_sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("updatedAt")).toString()
               > b.toMap().value(QStringLiteral("updatedAt")).toString();
    });
}

} // namespace Util
