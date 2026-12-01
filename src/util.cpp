#include "util.h"

#include <algorithm>

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QUrl>
#include <QRegularExpression>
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

QVariantMap row(const QString &kind, const QString &text, const QString &title,
                const QString &detail, const QVariantList &links)
{
    QVariantMap m;
    m[QStringLiteral("kind")] = kind;
    m[QStringLiteral("fromUser")] = kind == QLatin1String("user");
    m[QStringLiteral("text")] = text;
    m[QStringLiteral("title")] = title;
    m[QStringLiteral("detail")] = detail;
    m[QStringLiteral("links")] = links;
    return m;
}

namespace {

void addLink(QVariantList &links, QStringList &seen, const QString &url, const QString &title, int max)
{
    QString u = url.trimmed();
    while (!u.isEmpty() && QStringLiteral(".,;:)]}'\"").contains(u.at(u.length() - 1)))
        u.chop(1);
    if (u.isEmpty() || seen.contains(u) || links.size() >= max)
        return;
    seen << u;
    QVariantMap l;
    l[QStringLiteral("url")] = u;
    l[QStringLiteral("title")] = title.trimmed().isEmpty() ? u : title.simplified();
    links << l;
}

void walkLinks(const QVariant &v, QVariantList &links, QStringList &seen, int max)
{
    if (links.size() >= max)
        return;
    if (v.type() == QVariant::Map) {
        const QVariantMap m = v.toMap();
        const QString url = m.value(QStringLiteral("url")).toString();
        if (url.startsWith(QLatin1String("http")))
            addLink(links, seen, url, m.value(QStringLiteral("title")).toString(), max);
        for (auto it = m.constBegin(); it != m.constEnd(); ++it)
            if (it.key() != QLatin1String("url"))
                walkLinks(it.value(), links, seen, max);
    } else if (v.type() == QVariant::List) {
        for (const QVariant &x : v.toList())
            walkLinks(x, links, seen, max);
    } else if (v.type() == QVariant::String) {
        static const QRegularExpression re(QStringLiteral("https?://[^\\s<>\"'`]+"));
        QRegularExpressionMatchIterator it = re.globalMatch(v.toString());
        while (it.hasNext() && links.size() < max)
            addLink(links, seen, it.next().captured(0), QString(), max);
    }
}

} // namespace

QVariantList collectLinks(const QVariant &data, int max)
{
    QVariantList links;
    QStringList seen;
    walkLinks(data, links, seen, max);
    return links;
}

QString clip(const QString &text, int max)
{
    if (text.length() <= max)
        return text;
    return text.left(max) + QStringLiteral("\n\u2026 (%1 more characters)").arg(text.length() - max);
}

QString firstLine(const QString &text, int max)
{
    for (const QString &l : text.split(QLatin1Char('\n'))) {
        const QString t = l.simplified();
        if (!t.isEmpty())
            return t.length() > max ? t.left(max - 1) + QChar(0x2026) : t;
    }
    return QString();
}

} // namespace Util
