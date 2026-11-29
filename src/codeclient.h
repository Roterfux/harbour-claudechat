#ifndef CODECLIENT_H
#define CODECLIENT_H

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <QVariantList>

class Account;
class ListModel;
class Settings;

/*
 * Claude Code sessions (claude.ai/code, /v1/sessions): list, open one
 * (messages and tool calls, new events fetched every few seconds), send a
 * message, start a new session. Sessions are watched every 30 s while the
 * app runs, to notify when one stops working.
 */
class CodeClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QObject *sessions READ sessions CONSTANT)
    Q_PROPERTY(QObject *messages READ messages CONSTANT)
    Q_PROPERTY(QString sessionId READ sessionId NOTIFY sessionChanged)
    Q_PROPERTY(QString title READ title NOTIFY sessionChanged)
    Q_PROPERTY(QString status READ status NOTIFY sessionChanged)
    Q_PROPERTY(bool working READ working NOTIFY sessionChanged)
    Q_PROPERTY(bool anyWorking READ anyWorking NOTIFY sessionsChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(int loadedEvents READ loadedEvents NOTIFY loadingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(bool hasRepositories READ hasRepositories NOTIFY sessionsChanged)
    Q_PROPERTY(int generation READ generation NOTIFY sessionChanged)

public:
    CodeClient(Account *account, Settings *settings, QObject *parent = nullptr);

    QObject *sessions() const;
    QObject *messages() const;
    QString sessionId() const { return m_id; }
    QString title() const { return m_title; }
    QString status() const { return m_status; }
    bool working() const { return m_status == QLatin1String("running"); }
    bool anyWorking() const;
    bool loading() const { return m_loading; }
    int loadedEvents() const { return m_events.size(); }
    QString error() const { return m_error; }
    bool hasRepositories() const { return !repositories().isEmpty(); }
    int generation() const { return m_generation; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void open(const QString &id);
    Q_INVOKABLE void close();
    // A page closes "its" session only: pages are destroyed late, after a
    // notification tap may already have opened the next session.
    Q_INVOKABLE void release(int generation) { if (generation == m_generation) close(); }
    Q_INVOKABLE void reload();
    Q_INVOKABLE void send(const QString &text);
    Q_INVOKABLE QVariantList repositories() const;
    Q_INVOKABLE void createSession(const QString &repoUrl, const QString &prompt);
    Q_INVOKABLE QString fileAsCodeBlock(const QString &filePath);
    Q_INVOKABLE void markSeen(const QString &id);
    Q_INVOKABLE QString titleOf(const QString &id) const;

signals:
    void sessionsChanged();
    void sessionChanged();
    void loadingChanged();
    void errorChanged();
    void sessionFinished(const QString &sessionUuid, const QString &title, const QString &status);
    void sessionCreated(const QString &sessionUuid);

private:
    void setError(const QString &error);
    void setLoading(bool on);
    void fetchSessions(bool quiet);
    void rebuildList();
    void loadSession(bool quiet);
    void loadEvents(const QString &afterId, bool quiet);
    void loadOlder(const QString &beforeId);
    void pageDone();
    void addEvents(const QVariantList &events);
    void rebuildMessages();
    void saveEvents();
    void reset();

    Account *m_account;
    Settings *m_settings;
    ListModel *m_list;
    ListModel *m_messages;
    QTimer m_poll;
    QTimer m_watch;
    QVariantList m_sessions;                 // newest first, with setup data
    QHash<QString, QString> m_lastStatus;    // id -> status at the last check

    QString m_id;
    QString m_title;
    QString m_status;
    QVariantList m_events;                   // raw events of the open session
    QStringList m_eventIds;
    QString m_lastEventId;                   // newest event fetched
    int m_generation = 0;                    // counts open() calls
    int m_pages = 0;                         // page requests still running
    bool m_loading = false;
    QString m_error;
};

#endif
