#include "downloads.h"

#include "account.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>

Downloads::Downloads(Account *account, QObject *parent)
    : QObject(parent)
    , m_account(account)
{
}

void Downloads::fetch(const QString &source, const QString &name, const QString &content, const QString &chatId)
{
    const int colon = source.indexOf(QLatin1Char(':'));
    const QString kind = source.left(colon);
    const QString what = source.mid(colon + 1);
    if (kind == QLatin1String("inline")) {
        save(source, name, content.toUtf8());
        return;
    }

    QNetworkReply *r = nullptr;
    if (kind == QLatin1String("wiggle")) {
        // Endpoint as used by the claude.ai web client (not verified).
        if (chatId.isEmpty() || m_account->org().isEmpty()) {
            emit changed(source, QString(), tr("Open the chat first"), false);
            return;
        }
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("path"), what);
        r = m_account->get(QStringLiteral("/api/organizations/") + m_account->org() + QStringLiteral("/conversations/")
                           + chatId + QStringLiteral("/wiggle/download-file?") + q.toString(QUrl::FullyEncoded));
    } else if (kind == QLatin1String("api")) {
        QString path = what;
        path.replace(QLatin1String("{org}"), m_account->org());
        r = m_account->get(path);
    } else if (kind == QLatin1String("url")) {
        const QUrl url(what);
        if (url.host() == QLatin1String("claude.ai")) {
            r = m_account->get(url.path() + (url.hasQuery() ? QLatin1Char('?') + url.query(QUrl::FullyEncoded) : QString()));
        } else {
            QNetworkRequest req(url);
            req.setRawHeader("User-Agent", "Mozilla/5.0 (Sailfish OS) harbour-claudechat");
            req.setAttribute(QNetworkRequest::FollowRedirectsAttribute, true);
            r = m_account->nam()->get(req);
            m_account->track(r);
        }
    }
    if (!r) {
        emit changed(source, QString(), tr("Unknown file"), false);
        return;
    }
    emit changed(source, QString(), QString(), true);
    connect(r, &QNetworkReply::finished, this, [this, r, source, name]() {
        // Name from the server, if it gives one.
        QString fileName = name;
        const QString cd = QString::fromUtf8(r->rawHeader("Content-Disposition"));
        const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("filename=\"?([^\";]+)")).match(cd);
        if (m.hasMatch())
            fileName = m.captured(1);
        const Account::Result res = m_account->finish(r, false);   // a failed download never logs out
        if (!res.ok) {
            emit changed(source, QString(), tr("Download failed: %1").arg(res.error), false);
            return;
        }
        save(source, fileName, res.body);
    });
}

void Downloads::save(const QString &source, const QString &name, const QByteArray &data)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + QStringLiteral("/Claude");
    QDir().mkpath(dir);
    QString clean = QFileInfo(name).fileName();
    clean.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")), QStringLiteral("_"));
    if (clean.isEmpty())
        clean = QStringLiteral("file");
    const QFileInfo info(clean);
    QString target = dir + QLatin1Char('/') + clean;
    for (int n = 2; QFile::exists(target); ++n)
        target = dir + QLatin1Char('/') + info.completeBaseName() + QStringLiteral(" (%1)").arg(n)
                 + (info.suffix().isEmpty() ? QString() : QLatin1Char('.') + info.suffix());
    QFile f(target);
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size()) {
        emit changed(source, QString(), tr("Cannot save %1").arg(target), false);
        return;
    }
    f.close();
    emit changed(source, target, QString(), false);
}
