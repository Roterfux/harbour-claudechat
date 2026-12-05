#ifndef ACCOUNT_H
#define ACCOUNT_H

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QObject>
#include <QVariantList>

class QNetworkReply;
class Settings;

/*
 * The claude.ai account: session key, organization, plan usage, and the
 * one network layer for both APIs (chats on /api, Claude Code on /v1).
 *
 * Only the sessionKey cookie is sent, like a plain curl request. Web-client
 * headers (anthropic-client-platform, Origin) make claude.ai expect more
 * than the cookie and answer "Invalid authorization".
 */
class Account : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool hasKey READ hasKey NOTIFY keyChanged)
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY loggedInChanged)
    Q_PROPERTY(QString name READ name NOTIFY loggedInChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QVariantList usage READ usage NOTIFY usageChanged)
    Q_PROPERTY(QString usageError READ usageError NOTIFY usageChanged)
    Q_PROPERTY(QString usageSummary READ usageSummary NOTIFY usageChanged)

public:
    enum Api { Web, Code };

    struct Result {
        bool ok = false;
        int status = 0;
        QByteArray body;
        QString error;
    };

    explicit Account(Settings *settings, QObject *parent = nullptr);

    bool hasKey() const;
    bool loggedIn() const { return m_loggedIn; }
    QString name() const { return m_name; }
    QString org() const { return m_org; }
    bool busy() const { return m_busy > 0; }
    QString error() const { return m_error; }
    QVariantList usage() const { return m_usage; }
    QString usageError() const { return m_usageError; }
    QString usageSummary() const;

    // Accepts the bare value, "sessionKey=...", or a whole Cookie header.
    Q_INVOKABLE void setSessionKey(const QString &key);
    Q_INVOKABLE void connectAccount();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void refreshUsage();

    // Login in the app: the claude.ai page runs in a web view, which keeps
    // its cookies in the app's own Gecko profile (cookies.sqlite). Returns
    // the sessionKey stored there, or "" (none yet, or the one claude.ai
    // just rejected). removeWebLogin() deletes those cookies (log out).
    Q_INVOKABLE QString findWebKey() const;
    Q_INVOKABLE void removeWebLogin();

    // Requests. "tracked" ones count for the busy indicator.
    QNetworkRequest request(const QString &path, Api api = Web, bool json = false) const;
    QNetworkReply *get(const QString &path, Api api = Web, bool tracked = true);
    QNetworkReply *post(const QString &path, const QByteArray &json, Api api = Web, bool tracked = true);
    QNetworkReply *postRequest(const QNetworkRequest &req, const QByteArray &body, bool tracked = true);
    QNetworkReply *remove(const QString &path);
    QNetworkAccessManager *nam() { return &m_nam; }
    void track(QNetworkReply *reply);

    // Reads and frees the reply. On 401 (or 403 "account_session...") of the
    // web API the key is no longer valid: sessionInvalid().
    Result finish(QNetworkReply *reply, bool checkSession = true);

signals:
    void keyChanged();
    void loggedInChanged();
    void busyChanged();
    void errorChanged();
    void usageChanged();
    void sessionInvalid();
    void loggedOut();

private:
    void setLoggedIn(bool on);
    void setError(const QString &error);
    void setBusy(bool on);

    Settings *m_settings;
    QNetworkAccessManager m_nam;
    QString m_org;
    QString m_name;
    bool m_loggedIn = false;
    int m_busy = 0;
    QString m_error;
    QVariantList m_usage;
    QString m_usageError;
    QString m_rejectedKey;       // the key claude.ai said is no longer valid
};

#endif
