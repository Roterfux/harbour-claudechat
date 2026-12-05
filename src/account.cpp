#include "account.h"
#include "settings.h"
#include "util.h"

#include <algorithm>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUrl>

namespace {

const QString BaseUrl = QStringLiteral("https://claude.ai");
const QByteArray UserAgent = QByteArrayLiteral(
    "Mozilla/5.0 (X11; Linux x86_64; rv:128.0) Gecko/20100101 Firefox/128.0");

QString usageLabel(const QString &key)
{
    if (key == QLatin1String("five_hour"))
        return Account::tr("Current session (5 hours)");
    if (key == QLatin1String("seven_day"))
        return Account::tr("Weekly, all models");
    if (key == QLatin1String("seven_day_opus"))
        return Account::tr("Weekly, Opus");
    if (key == QLatin1String("seven_day_sonnet"))
        return Account::tr("Weekly, Sonnet");
    if (key == QLatin1String("seven_day_oauth_apps"))
        return Account::tr("Weekly, apps");
    if (key == QLatin1String("extra_usage"))
        return Account::tr("Extra usage");
    QString t = key;
    t.replace(QLatin1Char('_'), QLatin1Char(' '));
    return t.left(1).toUpper() + t.mid(1);
}

int usageOrder(const QString &key)
{
    static const QStringList order = { QStringLiteral("five_hour"), QStringLiteral("seven_day"),
                                       QStringLiteral("seven_day_opus"), QStringLiteral("seven_day_sonnet") };
    const int i = order.indexOf(key);
    return i < 0 ? order.size() : i;
}

} // namespace

Account::Account(Settings *settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
    connect(this, &Account::sessionInvalid, this, [this]() { m_rejectedKey = m_settings->sessionKey(); });
}

namespace {

// cookies.sqlite files of the web view's profile(s) in the app's own data
// and config dirs (where the Sailfish web view keeps its ".mozilla").
QStringList cookieFiles()
{
    QStringList roots;
    roots << QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
          << QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
          << QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QStringList files;
    for (const QString &root : roots) {
        QDirIterator it(root, QStringList() << QStringLiteral("cookies.sqlite"), QDir::Files | QDir::Hidden,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString f = it.next();
            if (!files.contains(f))
                files << f;
        }
    }
    return files;
}

}

QString Account::findWebKey() const
{
    // The web view keeps the database open: read a copy (with its write-ahead
    // log, which holds the newest cookies).
    const QString tmp = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/cookiecopy");
    QString key;
    for (const QString &file : cookieFiles()) {
        QDir(tmp).removeRecursively();
        QDir().mkpath(tmp);
        const QString copy = tmp + QStringLiteral("/cookies.sqlite");
        if (!QFile::copy(file, copy))
            continue;
        QFile::copy(file + QStringLiteral("-wal"), copy + QStringLiteral("-wal"));
        QFile::copy(file + QStringLiteral("-shm"), copy + QStringLiteral("-shm"));
        const QString name = QStringLiteral("webcookies");
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
            db.setDatabaseName(copy);
            if (db.open()) {
                QSqlQuery q(db);
                q.prepare(QStringLiteral("SELECT value FROM moz_cookies WHERE name = 'sessionKey' "
                                         "AND (host = 'claude.ai' OR host = '.claude.ai') "
                                         "ORDER BY lastAccessed DESC"));
                if (q.exec()) {
                    while (q.next() && key.isEmpty()) {
                        const QString v = q.value(0).toString().trimmed();
                        if (v.length() > 20 && v != m_rejectedKey)
                            key = v;
                    }
                }
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(name);
        if (!key.isEmpty())
            break;
    }
    QDir(tmp).removeRecursively();
    return key;
}

void Account::removeWebLogin()
{
    for (const QString &file : cookieFiles()) {
        QFile::remove(file);
        QFile::remove(file + QStringLiteral("-wal"));
        QFile::remove(file + QStringLiteral("-shm"));
    }
}

bool Account::hasKey() const
{
    return !m_settings->sessionKey().isEmpty();
}

void Account::setSessionKey(const QString &key)
{
    QString k = key;
    const int at = k.indexOf(QLatin1String("sessionKey="));
    if (at >= 0) {
        k = k.mid(at + 11);
        const int end = k.indexOf(QLatin1Char(';'));
        if (end >= 0)
            k = k.left(end);
    }
    // Spaces, line breaks and quotes picked up while copying.
    QString clean;
    for (const QChar c : k) {
        if (!c.isSpace() && c != QLatin1Char('"') && c != QLatin1Char('\''))
            clean += c;
    }
    m_settings->setSessionKey(clean);
    emit keyChanged();
    connectAccount();
}

void Account::logout()
{
    removeWebLogin();
    m_settings->forgetAccount();
    Util::clearCache();
    m_org.clear();
    m_name.clear();
    m_usage.clear();
    m_usageError.clear();
    setError(QString());
    emit usageChanged();
    emit keyChanged();
    setLoggedIn(false);
    emit loggedOut();
}

QNetworkRequest Account::request(const QString &path, Api api, bool json) const
{
    QNetworkRequest req(QUrl(BaseUrl + path));
    req.setRawHeader("Cookie", "sessionKey=" + m_settings->sessionKey().toUtf8());
    req.setRawHeader("User-Agent", UserAgent);
    req.setRawHeader("Accept", "application/json");
    if (api == Code) {
        req.setRawHeader("anthropic-version", "2023-06-01");
        req.setRawHeader("anthropic-beta", "ccr-byoc-2025-07-29");
        req.setRawHeader("x-organization-uuid", m_org.toUtf8());
    }
    req.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    req.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    if (json)
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    return req;
}

void Account::track(QNetworkReply *reply)
{
    setBusy(true);
    connect(reply, &QNetworkReply::finished, this, [this]() { setBusy(false); });
}

QNetworkReply *Account::get(const QString &path, Api api, bool tracked)
{
    QNetworkReply *r = m_nam.get(request(path, api));
    if (tracked)
        track(r);
    return r;
}

QNetworkReply *Account::post(const QString &path, const QByteArray &json, Api api, bool tracked)
{
    return postRequest(request(path, api, true), json, tracked);
}

QNetworkReply *Account::postRequest(const QNetworkRequest &req, const QByteArray &body, bool tracked)
{
    QNetworkReply *r = m_nam.post(req, body);
    if (tracked)
        track(r);
    return r;
}

QNetworkReply *Account::remove(const QString &path)
{
    QNetworkReply *r = m_nam.deleteResource(request(path));
    track(r);
    return r;
}

Account::Result Account::finish(QNetworkReply *reply, bool checkSession)
{
    reply->deleteLater();
    Result res;
    res.body = reply->readAll();
    res.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() == QNetworkReply::NoError && res.status >= 200 && res.status < 300) {
        res.ok = true;
        return res;
    }
    if (reply->error() == QNetworkReply::OperationCanceledError) {
        res.error = tr("Cancelled");
        return res;
    }
    const QJsonObject err = QJsonDocument::fromJson(res.body).object().value(QStringLiteral("error")).toObject();
    res.error = err.value(QStringLiteral("message")).toString();
    if (res.error.isEmpty())
        res.error = res.status ? QStringLiteral("HTTP %1").arg(res.status) : reply->errorString();
    else if (res.status)
        res.error += QStringLiteral(" (HTTP %1)").arg(res.status);

    const bool sessionGone = res.status == 401
            || (res.status == 403 && err.value(QStringLiteral("details")).toObject()
                    .value(QStringLiteral("error_code")).toString().startsWith(QLatin1String("account_session")));
    if (checkSession && sessionGone && m_loggedIn) {
        setLoggedIn(false);
        emit sessionInvalid();
    }
    return res;
}

void Account::setLoggedIn(bool on)
{
    if (m_loggedIn == on)
        return;
    m_loggedIn = on;
    emit loggedInChanged();
}

void Account::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}

void Account::setBusy(bool on)
{
    const bool was = busy();
    m_busy = qMax(0, m_busy + (on ? 1 : -1));
    if (was != busy())
        emit busyChanged();
}

// Checks the key and picks the organization to work in (the first one that
// can chat).
void Account::connectAccount()
{
    if (!hasKey())
        return;
    setError(QString());
    QNetworkReply *r = get(QStringLiteral("/api/organizations"));
    connect(r, &QNetworkReply::finished, this, [this, r]() {
        const Result res = finish(r, false);
        if (!res.ok) {
            setError(res.error);
            if (res.status == 401 || res.status == 403)
                emit sessionInvalid();
            return;
        }
        const QJsonArray orgs = QJsonDocument::fromJson(res.body).array();
        QJsonObject pick;
        for (const QJsonValue &v : orgs) {
            const QJsonObject o = v.toObject();
            if (o.value(QStringLiteral("capabilities")).toArray().contains(QStringLiteral("chat"))) {
                pick = o;
                break;
            }
        }
        if (pick.isEmpty() && !orgs.isEmpty())
            pick = orgs.first().toObject();
        if (pick.isEmpty()) {
            setError(tr("No claude.ai organization found for this key"));
            return;
        }
        m_org = pick.value(QStringLiteral("uuid")).toString();
        m_name = pick.value(QStringLiteral("name")).toString();
        setLoggedIn(true);
        refreshUsage();
    });
}

QString Account::usageSummary() const
{
    QStringList parts;
    for (const QVariant &v : m_usage) {
        const QVariantMap u = v.toMap();
        const QString key = u.value(QStringLiteral("key")).toString();
        const int pct = qRound(u.value(QStringLiteral("percent")).toDouble());
        if (key == QLatin1String("five_hour"))
            parts << tr("5h %1%").arg(pct);
        else if (key == QLatin1String("seven_day"))
            parts << tr("week %1%").arg(pct);
    }
    return parts.join(QStringLiteral(" · "));
}

// Plan usage limits (claude.ai settings > Usage): every window object with a
// "utilization" (percent used) and usually "resets_at".
void Account::refreshUsage()
{
    if (m_org.isEmpty())
        return;
    QNetworkReply *r = get(QStringLiteral("/api/organizations/") + m_org + QStringLiteral("/usage"), Web, false);
    connect(r, &QNetworkReply::finished, this, [this, r]() {
        const Result res = finish(r);
        if (!res.ok) {
            m_usageError = res.error;
            emit usageChanged();
            return;
        }
        const QJsonObject obj = QJsonDocument::fromJson(res.body).object();
        QList<QVariantMap> items;
        for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
            const QJsonObject w = it.value().toObject();
            if (w.isEmpty() || !w.contains(QStringLiteral("utilization")))
                continue;
            if (w.contains(QStringLiteral("is_enabled")) && !w.value(QStringLiteral("is_enabled")).toBool())
                continue;
            const QJsonValue u = w.value(QStringLiteral("utilization"));
            if (u.isNull())
                continue;
            QVariantMap m;
            m[QStringLiteral("key")] = it.key();
            m[QStringLiteral("label")] = usageLabel(it.key());
            m[QStringLiteral("percent")] = u.toDouble();
            m[QStringLiteral("resetsAt")] = w.value(QStringLiteral("resets_at")).toString();
            items << m;
        }
        std::sort(items.begin(), items.end(), [](const QVariantMap &a, const QVariantMap &b) {
            const QString ka = a.value(QStringLiteral("key")).toString();
            const QString kb = b.value(QStringLiteral("key")).toString();
            const int oa = usageOrder(ka), ob = usageOrder(kb);
            return oa != ob ? oa < ob : ka < kb;
        });
        m_usage.clear();
        for (const QVariantMap &m : items)
            m_usage << m;
        m_usageError = m_usage.isEmpty() ? tr("No usage data in the answer") : QString();
        emit usageChanged();
    });
}
