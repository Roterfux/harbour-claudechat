#include "util.h"

#include <algorithm>

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QMap>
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

namespace Util {

QVariantMap fileRow(const QString &name, const QString &source, const QString &content)
{
    QVariantMap r = row(QStringLiteral("file"), content, name, source);
    return r;
}

static void walkFiles(const QVariant &v, QVariantList &rows, QStringList &seen)
{
    if (v.type() == QVariant::String) {
        static const QRegularExpression re(QStringLiteral(
            "https?://[^\\s\"'<>()\\[\\]]+?\\.(pdf|zip|gz|tgz|bz2|xz|7z|rar|tar|docx?|xlsx?|pptx?|odt|ods|odp|csv|tsv|"
            "json|xml|txt|md|rtf|epub|png|jpe?g|gif|webp|svg|bmp|heic|mp3|m4a|ogg|opus|flac|wav|mp4|m4v|mkv|webm|mov|avi|"
            "apk|rpm|deb|exe|msi|dmg|iso|img|bin|ics|vcf|kml|gpx|ttf|otf|woff2?)(?=$|[?#\\s\"'<>()\\[\\],;])"),
            QRegularExpression::CaseInsensitiveOption);
        QRegularExpressionMatchIterator it = re.globalMatch(v.toString());
        while (it.hasNext()) {
            const QString url = it.next().captured(0);
            const QString source = QStringLiteral("url:") + url;
            if (seen.contains(source))
                continue;
            seen << source;
            const QString path = QUrl(url).path();
            rows << fileRow(QUrl::fromPercentEncoding(path.mid(path.lastIndexOf(QLatin1Char('/')) + 1).toUtf8()), source);
        }
    } else if (v.type() == QVariant::List) {
        for (const QVariant &x : v.toList())
            walkFiles(x, rows, seen);
    } else if (v.type() == QVariant::Map) {
        const QVariantMap m = v.toMap();
        for (auto it = m.constBegin(); it != m.constEnd(); ++it)
            walkFiles(it.value(), rows, seen);
    }
}

void fileLinks(const QVariant &data, QVariantList &rows, QStringList &seen)
{
    walkFiles(data, rows, seen);
}

QString artifactFileName(const QString &title, const QString &type, const QString &language)
{
    QString ext;
    if (type == QLatin1String("text/markdown")) ext = QStringLiteral("md");
    else if (type == QLatin1String("text/html")) ext = QStringLiteral("html");
    else if (type == QLatin1String("image/svg+xml")) ext = QStringLiteral("svg");
    else if (type == QLatin1String("application/vnd.ant.react")) ext = QStringLiteral("jsx");
    else if (type == QLatin1String("application/vnd.ant.mermaid")) ext = QStringLiteral("mmd");
    else if (!language.isEmpty()) {
        static const QMap<QString, QString> map = {
            { "python", "py" }, { "javascript", "js" }, { "typescript", "ts" }, { "bash", "sh" }, { "shell", "sh" },
            { "cpp", "cpp" }, { "c++", "cpp" }, { "csharp", "cs" }, { "ruby", "rb" }, { "rust", "rs" },
            { "kotlin", "kt" }, { "markdown", "md" }, { "yaml", "yml" }, { "plaintext", "txt" }, { "text", "txt" } };
        ext = map.value(language.toLower(), language.toLower());
    } else ext = QStringLiteral("txt");
    QString base = title.trimmed().isEmpty() ? QStringLiteral("artifact") : title.trimmed();
    if (base.endsWith(QLatin1Char('.') + ext, Qt::CaseInsensitive))
        return base;
    return base + QLatin1Char('.') + ext;
}

}
