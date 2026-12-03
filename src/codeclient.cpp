#include "codeclient.h"
#include "account.h"
#include "listmodel.h"
#include "settings.h"
#include "util.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>

namespace {

QString str(const QVariantMap &m, const char *key)
{
    return m.value(QLatin1String(key)).toString();
}

QString eventId(const QVariantMap &ev)
{
    const QString uuid = str(ev, "uuid");
    return uuid.isEmpty() ? str(ev, "id") : uuid;
}

// One line for a tool call, like the desktop app: "Bash(git status)".
QString toolSummary(const QVariantMap &block)
{
    const QString name = str(block, "name");
    const QVariantMap in = block.value(QStringLiteral("input")).toMap();
    static const char *keys[] = { "command", "file_path", "path", "pattern", "url", "query",
                                  "description", "prompt", nullptr };
    QString detail;
    for (int i = 0; keys[i] && detail.isEmpty(); ++i)
        detail = str(in, keys[i]);
    detail = detail.simplified();
    if (detail.length() > 160)
        detail = detail.left(157) + QStringLiteral("...");
    return detail.isEmpty() ? name : name + QLatin1Char('(') + detail + QLatin1Char(')');
}

// Plans and to-do lists as text, like the desktop app shows them:
// ExitPlanMode's plan, TodoWrite's list (☑ done, ◐ in progress, ☐ open).
// Empty: an ordinary tool call.
QString planText(const QVariantMap &block)
{
    const QString name = str(block, "name");
    const QVariantMap in = block.value(QStringLiteral("input")).toMap();
    if (name == QLatin1String("ExitPlanMode") && !str(in, "plan").trimmed().isEmpty())
        return QStringLiteral("**%1**\n\n%2").arg(CodeClient::tr("Plan"), str(in, "plan"));
    if (name == QLatin1String("TodoWrite")) {
        QStringList lines;
        for (const QVariant &v : in.value(QStringLiteral("todos")).toList()) {
            const QVariantMap t = v.toMap();
            const QString status = str(t, "status");
            if (status == QLatin1String("completed"))
                lines << QStringLiteral("- \u2611 ~~%1~~").arg(str(t, "content"));
            else if (status == QLatin1String("in_progress"))
                lines << QStringLiteral("- \u25d0 **%1**").arg(str(t, "activeForm").isEmpty() ? str(t, "content")
                                                                                              : str(t, "activeForm"));
            else
                lines << QStringLiteral("- \u2610 %1").arg(str(t, "content"));
        }
        if (!lines.isEmpty())
            return QStringLiteral("**%1**\n\n%2").arg(CodeClient::tr("To-dos"), lines.join(QLatin1Char('\n')));
    }
    return QString();
}

// Text that is not meant for people (system reminders, command output tags).
bool isTechnical(const QString &text)
{
    const QString t = text.trimmed();
    return t.isEmpty() || t.startsWith(QLatin1Char('<')) || t.startsWith(QLatin1String("Caveat:"))
           || t.startsWith(QLatin1String("[Request interrupted"));
}

QVariantMap userEvent(const QString &sessionId, const QString &text)
{
    QVariantMap message;
    message[QStringLiteral("role")] = QStringLiteral("user");
    message[QStringLiteral("content")] = text;
    QVariantMap ev;
    ev[QStringLiteral("uuid")] = Util::newUuid();
    ev[QStringLiteral("session_id")] = sessionId;
    ev[QStringLiteral("type")] = QStringLiteral("user");
    ev[QStringLiteral("parent_tool_use_id")] = QVariant();
    ev[QStringLiteral("message")] = message;
    return ev;
}

QString eventsCache(const QString &id)
{
    return QStringLiteral("code-") + id;
}

} // namespace

CodeClient::CodeClient(Account *account, Settings *settings, QObject *parent)
    : QObject(parent), m_account(account), m_settings(settings)
{
    m_list = new ListModel({ QStringLiteral("id"), QStringLiteral("title"), QStringLiteral("status"),
                             QStringLiteral("updatedAt"), QStringLiteral("unseen") }, QStringLiteral("id"), this);
    m_messages = new ListModel({ QStringLiteral("kind"), QStringLiteral("fromUser"), QStringLiteral("text"),
                                 QStringLiteral("title"), QStringLiteral("detail"), QStringLiteral("links") },
                               QString(), this);

    // The open session keeps working in the cloud: fetch new events.
    m_poll.setInterval(4000);
    connect(&m_poll, &QTimer::timeout, this, [this]() { loadSession(true); });
    // All sessions: notice when one stops working.
    m_watch.setInterval(30000);
    connect(&m_watch, &QTimer::timeout, this, [this]() { fetchSessions(true); });

    connect(m_account, &Account::loggedInChanged, this, [this]() {
        if (m_account->loggedIn()) {
            fetchSessions(true);
            m_watch.start();
        } else {
            m_watch.stop();
            m_poll.stop();
        }
    });
    connect(m_account, &Account::loggedOut, this, &CodeClient::reset);
    connect(m_settings, &Settings::seenChanged, this, &CodeClient::rebuildList);
}

QObject *CodeClient::sessions() const { return m_list; }
QObject *CodeClient::messages() const { return m_messages; }

void CodeClient::reset()
{
    close();
    m_sessions.clear();
    m_lastStatus.clear();
    rebuildList();
    setError(QString());
}

void CodeClient::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}

void CodeClient::setLoading(bool on)
{
    m_loading = on;
    emit loadingChanged();
}

bool CodeClient::anyWorking() const
{
    for (const QVariant &v : m_sessions)
        if (v.toMap().value(QStringLiteral("status")).toString() == QLatin1String("running"))
            return true;
    return false;
}

QString CodeClient::titleOf(const QString &id) const
{
    for (const QVariant &v : m_sessions)
        if (v.toMap().value(QStringLiteral("id")).toString() == id)
            return v.toMap().value(QStringLiteral("title")).toString();
    return QString();
}

void CodeClient::markSeen(const QString &id)
{
    for (const QVariant &v : m_sessions) {
        const QVariantMap s = v.toMap();
        if (s.value(QStringLiteral("id")).toString() == id)
            m_settings->markSeen(id, s.value(QStringLiteral("updatedAt")).toString());
    }
}

void CodeClient::rebuildList()
{
    QVariantList shown;
    for (const QVariant &v : m_sessions) {
        QVariantMap s = v.toMap();
        s[QStringLiteral("unseen")] = m_settings->isUnseen(s.value(QStringLiteral("id")).toString(),
                                                           s.value(QStringLiteral("updatedAt")).toString());
        shown << s;
    }
    m_list->setItems(shown);
}

void CodeClient::refresh()
{
    fetchSessions(false);
}

void CodeClient::fetchSessions(bool quiet)
{
    if (m_account->org().isEmpty())
        return;
    if (m_sessions.isEmpty()) {
        m_sessions = Util::readCache(QStringLiteral("sessions-") + m_account->org()).toList();
        rebuildList();
        emit sessionsChanged();
    }
    QNetworkReply *r = m_account->get(QStringLiteral("/v1/sessions?limit=50"), Account::Code, !quiet);
    connect(r, &QNetworkReply::finished, this, [this, r, quiet]() {
        const Account::Result res = m_account->finish(r, false);
        if (!res.ok) {
            if (!quiet)
                setError(res.error);
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(res.body);
        const QVariantList list = doc.isArray() ? doc.array().toVariantList()
                                                : doc.object().value(QStringLiteral("data")).toArray().toVariantList();
        QVariantList fresh;
        for (const QVariant &v : list) {
            const QVariantMap s = v.toMap();
            QVariantMap m;
            const QString id = str(s, "id");
            const QString status = str(s, "session_status");
            m[QStringLiteral("id")] = id;
            m[QStringLiteral("title")] = str(s, "title");
            m[QStringLiteral("status")] = status;
            m[QStringLiteral("updatedAt")] = str(s, "updated_at");
            // Setup that new sessions reuse: environment, repository, model.
            m[QStringLiteral("environmentId")] = str(s, "environment_id");
            const QVariantMap ctx = s.value(QStringLiteral("session_context")).toMap();
            m[QStringLiteral("model")] = ctx.value(QStringLiteral("model")).toString();
            for (const QVariant &src : ctx.value(QStringLiteral("sources")).toList()) {
                const QVariantMap sm = src.toMap();
                if (str(sm, "type") == QLatin1String("git_repository") && !str(sm, "url").isEmpty()) {
                    m[QStringLiteral("repoUrl")] = str(sm, "url");
                    break;
                }
            }
            fresh << m;

            const QString before = m_lastStatus.value(id);
            if (before == QLatin1String("running") && status != before && !status.isEmpty())
                emit sessionFinished(id, str(s, "title"), status);
            m_lastStatus.insert(id, status);
        }
        Util::sortByUpdated(fresh);
        setError(QString());
        m_settings->remember(fresh, QStringLiteral("id"));
        if (fresh != m_sessions) {
            m_sessions = fresh;
            Util::writeCache(QStringLiteral("sessions-") + m_account->org(), m_sessions);
        }
        if (!m_id.isEmpty())
            markSeen(m_id);   // the session on screen counts as seen
        rebuildList();
        emit sessionsChanged();
    });
}

void CodeClient::open(const QString &id)
{
    ++m_generation;
    m_id = id;
    m_title = titleOf(id);
    m_status.clear();
    for (const QVariant &v : m_sessions)
        if (v.toMap().value(QStringLiteral("id")).toString() == id)
            m_status = v.toMap().value(QStringLiteral("status")).toString();
    m_events.clear();
    m_eventIds.clear();
    m_lastEventId.clear();
    m_pages = 0;
    setError(QString());
    markSeen(id);

    // Events saved on the last visit: shown at once, only newer ones fetched.
    const QVariantMap saved = Util::readCache(eventsCache(id)).toMap();
    const QString savedLast = saved.value(QStringLiteral("lastId")).toString();
    if (!savedLast.isEmpty()) {
        addEvents(saved.value(QStringLiteral("events")).toList());
        m_lastEventId = savedLast;
    }
    const bool haveSaved = !m_events.isEmpty();
    rebuildMessages();
    emit sessionChanged();
    setLoading(!haveSaved);
    loadSession(haveSaved);
    // Sessions saved by versions before 0.13.1 may lack their oldest events.
    if (haveSaved && m_events.size() >= 500) {
        const QString first = eventId(m_events.first().toMap());
        if (!first.isEmpty()) {
            ++m_pages;
            loadOlder(first);
        }
    }
    m_poll.start();
}

void CodeClient::close()
{
    m_poll.stop();
    saveEvents();
    m_id.clear();
    m_title.clear();
    m_status.clear();
    m_events.clear();
    m_eventIds.clear();
    m_lastEventId.clear();
    m_messages->setItems(QVariantList());
    m_loading = false;
    emit loadingChanged();
    emit sessionChanged();
}

void CodeClient::reload()
{
    if (!m_id.isEmpty())
        open(m_id);
}

void CodeClient::saveEvents()
{
    if (m_id.isEmpty() || m_lastEventId.isEmpty() || m_events.isEmpty())
        return;
    QVariantMap saved;
    saved[QStringLiteral("lastId")] = m_lastEventId;
    saved[QStringLiteral("events")] = m_events;
    Util::writeCache(eventsCache(m_id), saved);
}

// Session details (title, status), then new events.
void CodeClient::loadSession(bool quiet)
{
    if (m_id.isEmpty())
        return;
    const QString id = m_id;
    QNetworkReply *r = m_account->get(QStringLiteral("/v1/sessions/") + id, Account::Code, !quiet);
    connect(r, &QNetworkReply::finished, this, [this, r, id, quiet]() {
        const Account::Result res = m_account->finish(r, false);
        if (id != m_id)
            return;
        if (!res.ok) {
            if (!quiet)
                setError(res.error);
            if (m_pages == 0)
                setLoading(false);
            return;
        }
        const QJsonObject s = QJsonDocument::fromJson(res.body).object();
        const QString title = s.value(QStringLiteral("title")).toString();
        const QString status = s.value(QStringLiteral("session_status")).toString();
        if (!status.isEmpty() && status != m_status) {
            const QString before = m_lastStatus.value(id);
            m_lastStatus.insert(id, status);
            if (before == QLatin1String("running"))
                emit sessionFinished(id, title.isEmpty() ? m_title : title, status);
        }
        if ((!title.isEmpty() && title != m_title) || status != m_status) {
            if (!title.isEmpty())
                m_title = title;
            m_status = status;
            emit sessionChanged();
        }
        loadEvents(m_lastEventId, quiet);
    });
}

// Pages of events after the newest known one. Without a cursor the server
// may answer with the newest page, "has_more" then meaning older events:
// those are fetched as well (loadOlder), or they would be missing.
void CodeClient::loadEvents(const QString &afterId, bool quiet)
{
    const QString id = m_id;
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("limit"), QStringLiteral("500"));
    if (!afterId.isEmpty())
        q.addQueryItem(QStringLiteral("after_id"), afterId);
    QNetworkReply *r = m_account->get(QStringLiteral("/v1/sessions/") + id + QStringLiteral("/events?")
                                      + q.toString(QUrl::FullyEncoded), Account::Code, !quiet);
    const bool fromStart = afterId.isEmpty();
    ++m_pages;
    connect(r, &QNetworkReply::finished, this, [this, r, id, quiet, fromStart]() {
        const Account::Result res = m_account->finish(r, false);
        if (id != m_id)
            return;
        if (!res.ok) {
            if (!quiet)
                setError(res.error);
            pageDone();
            return;
        }
        const QJsonObject page = QJsonDocument::fromJson(res.body).object();
        const QVariantList events = page.value(QStringLiteral("data")).toArray().toVariantList();
        const QString first = page.value(QStringLiteral("first_id")).toString();
        const QString last = page.value(QStringLiteral("last_id")).toString();
        const bool more = page.value(QStringLiteral("has_more")).toBool();
        const int before = m_events.size();
        addEvents(events);
        if (!last.isEmpty())
            m_lastEventId = last;
        if (m_events.size() != before) {
            rebuildMessages();
            if (m_loading)
                emit loadingChanged();   // loadedEvents grew
        }
        if (fromStart && more && !first.isEmpty()) {
            ++m_pages;
            loadOlder(first);
        }
        if (more && !last.isEmpty() && !events.isEmpty())
            loadEvents(last, quiet);
        else if (!events.isEmpty())
            saveEvents();
        pageDone();
    });
}

void CodeClient::loadOlder(const QString &beforeId)
{
    const QString id = m_id;
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("limit"), QStringLiteral("500"));
    q.addQueryItem(QStringLiteral("before_id"), beforeId);
    QNetworkReply *r = m_account->get(QStringLiteral("/v1/sessions/") + id + QStringLiteral("/events?")
                                      + q.toString(QUrl::FullyEncoded), Account::Code, false);
    connect(r, &QNetworkReply::finished, this, [this, r, id, beforeId]() {
        const Account::Result res = m_account->finish(r, false);
        if (id != m_id)
            return;
        QVariantList older;
        QString first;
        bool more = false;
        if (res.ok) {
            const QJsonObject page = QJsonDocument::fromJson(res.body).object();
            for (const QVariant &v : page.value(QStringLiteral("data")).toArray().toVariantList()) {
                const QString eid = eventId(v.toMap());
                if (eid.isEmpty() || !m_eventIds.contains(eid))
                    older << v;
            }
            first = page.value(QStringLiteral("first_id")).toString();
            more = page.value(QStringLiteral("has_more")).toBool();
        }
        if (!older.isEmpty()) {
            const QVariantList all = older + m_events;
            m_events.clear();
            m_eventIds.clear();
            addEvents(all);
            rebuildMessages();
            if (m_loading)
                emit loadingChanged();
            if (more && !first.isEmpty() && first != beforeId) {
                loadOlder(first);   // same page count: this request goes on
                return;
            }
            saveEvents();
        }
        pageDone();
    });
}

void CodeClient::pageDone()
{
    if (--m_pages <= 0) {
        m_pages = 0;
        if (m_loading)
            setLoading(false);
    }
}

void CodeClient::addEvents(const QVariantList &events)
{
    for (const QVariant &v : events) {
        const QVariantMap ev = v.toMap();
        const QString eid = eventId(ev);
        if (!eid.isEmpty()) {
            if (m_eventIds.contains(eid))
                continue;
            m_eventIds << eid;
        }
        m_events << ev;
    }
}

// Display rows from the events (Claude Code SDK messages): your text and
// Claude's text as bubbles; tool calls, tool results, thinking and technical
// text (system reminders, command output) as small rows that open on tap.
void CodeClient::rebuildMessages()
{
    QVariantList shown;
    QStringList seen;            // sources of file rows already shown
    for (const QVariant &v : m_events) {
        const QVariantMap ev = v.toMap();
        const QString type = str(ev, "type");
        if (type != QLatin1String("user") && type != QLatin1String("assistant"))
            continue;
        const QVariant content = ev.value(QStringLiteral("message")).toMap().value(QStringLiteral("content"));
        if (content.type() == QVariant::String) {
            const QString t = content.toString();
            if (t.trimmed().isEmpty())
                continue;
            shown << (isTechnical(t) ? Util::row(QStringLiteral("note"), QString(), Util::firstLine(t), Util::clip(t),
                                                 Util::collectLinks(t))
                                     : Util::row(type, t));
            Util::fileLinks(t, shown, seen);
            continue;
        }
        for (const QVariant &b : content.toList()) {
            const QVariantMap block = b.toMap();
            const QString bt = str(block, "type");
            QVariantList files;
            Util::fileLinks(block, files, seen);
            if (bt == QLatin1String("tool_use")) {
                // Files Claude writes: saved from the text in the event.
                const QVariantMap in = block.value(QStringLiteral("input")).toMap();
                const QString path = str(in, "file_path");
                const QString text = str(in, "content");
                const QString source = QStringLiteral("inline:") + str(block, "id") + QLatin1Char('/') + path;
                if (!path.isEmpty() && !text.isEmpty() && !seen.contains(source)) {
                    seen << source;
                    files.prepend(Util::fileRow(path.mid(path.lastIndexOf(QLatin1Char('/')) + 1), source, text));
                }
            }
            if (bt == QLatin1String("text")) {
                const QString t = str(block, "text");
                if (t.trimmed().isEmpty())
                    continue;
                shown << (isTechnical(t) ? Util::row(QStringLiteral("note"), QString(), Util::firstLine(t),
                                                     Util::clip(t), Util::collectLinks(t))
                                         : Util::row(type, t));
            } else if (bt == QLatin1String("tool_use")) {
                const QString plan = planText(block);
                if (!plan.isEmpty()) {
                    shown << Util::row(QStringLiteral("assistant"), plan);
                    shown += files;
                    continue;
                }
                const QVariant input = block.value(QStringLiteral("input"));
                const QString json = QString::fromUtf8(QJsonDocument::fromVariant(input).toJson(QJsonDocument::Indented));
                shown << Util::row(QStringLiteral("tool"), QString(), toolSummary(block), Util::clip(json.trimmed()),
                                   Util::collectLinks(input));
            } else if (bt == QLatin1String("tool_result")) {
                const QVariant c = block.value(QStringLiteral("content"));
                QString text;
                if (c.type() == QVariant::String) {
                    text = c.toString();
                } else {
                    QStringList parts;
                    for (const QVariant &x : c.toList()) {
                        const QString t = x.toMap().value(QStringLiteral("text")).toString();
                        if (!t.isEmpty())
                            parts << t;
                    }
                    text = parts.join(QStringLiteral("\n\n"));
                }
                QString title = Util::firstLine(text);
                if (block.value(QStringLiteral("is_error")).toBool())
                    title = tr("Error: %1").arg(title);
                shown << Util::row(QStringLiteral("result"), QString(), title.isEmpty() ? tr("Result (empty)") : title,
                                   Util::clip(text), Util::collectLinks(c));
            } else if (bt == QLatin1String("thinking")) {
                const QString t = str(block, "thinking");
                if (!t.trimmed().isEmpty())
                    shown << Util::row(QStringLiteral("thinking"), QString(), tr("Thought process"), Util::clip(t, 20000));
            }
            shown += files;
        }
    }
    m_messages->setItems(shown);
}

void CodeClient::send(const QString &text)
{
    const QString msg = text.trimmed();
    if (msg.isEmpty() || m_id.isEmpty())
        return;
    const QVariantMap ev = userEvent(m_id, msg);
    QJsonObject body;
    body[QStringLiteral("events")] = QJsonArray() << QJsonObject::fromVariantMap(ev);

    // Shown at once; the poll brings Claude's work.
    addEvents(QVariantList() << ev);
    rebuildMessages();

    QNetworkReply *r = m_account->post(QStringLiteral("/v1/sessions/") + m_id + QStringLiteral("/events"),
                                       QJsonDocument(body).toJson(QJsonDocument::Compact), Account::Code);
    connect(r, &QNetworkReply::finished, this, [this, r]() {
        const Account::Result res = m_account->finish(r, false);
        if (res.ok) {
            setError(QString());
            loadSession(true);
        } else {
            setError(res.error);
        }
    });
}

QVariantList CodeClient::repositories() const
{
    QVariantList list;
    QStringList seen;
    for (const QVariant &v : m_sessions) {   // newest first
        const QVariantMap s = v.toMap();
        const QString url = s.value(QStringLiteral("repoUrl")).toString();
        if (url.isEmpty() || s.value(QStringLiteral("environmentId")).toString().isEmpty() || seen.contains(url))
            continue;
        seen << url;
        QString repo = url;
        repo.remove(QRegularExpression(QStringLiteral("^https?://(www\\.)?github\\.com/")));
        repo.remove(QRegularExpression(QStringLiteral("\\.git$")));
        QVariantMap m;
        m[QStringLiteral("repo")] = repo;
        m[QStringLiteral("url")] = url;
        list << m;
    }
    return list;
}

// A new session reuses environment and model of the newest session with the
// same repository.
void CodeClient::createSession(const QString &repoUrl, const QString &prompt)
{
    const QString text = prompt.trimmed();
    if (text.isEmpty() || repoUrl.isEmpty())
        return;
    QVariantMap tmpl;
    for (const QVariant &v : m_sessions) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("repoUrl")).toString() == repoUrl
                && !m.value(QStringLiteral("environmentId")).toString().isEmpty()) {
            tmpl = m;
            break;
        }
    }
    if (tmpl.isEmpty()) {
        setError(tr("No session with this repository to copy the setup from"));
        return;
    }

    QJsonObject event;
    event[QStringLiteral("type")] = QStringLiteral("event");
    event[QStringLiteral("data")] = QJsonObject::fromVariantMap(userEvent(QString(), text));
    QJsonObject source;
    source[QStringLiteral("type")] = QStringLiteral("git_repository");
    source[QStringLiteral("url")] = repoUrl;
    QJsonObject ctx;
    ctx[QStringLiteral("sources")] = QJsonArray() << source;
    if (!tmpl.value(QStringLiteral("model")).toString().isEmpty())
        ctx[QStringLiteral("model")] = tmpl.value(QStringLiteral("model")).toString();
    QJsonObject body;
    body[QStringLiteral("title")] = text.left(60).simplified();
    body[QStringLiteral("events")] = QJsonArray() << event;
    body[QStringLiteral("session_context")] = ctx;
    body[QStringLiteral("environment_id")] = tmpl.value(QStringLiteral("environmentId")).toString();

    setError(QString());
    QNetworkReply *r = m_account->post(QStringLiteral("/v1/sessions"),
                                       QJsonDocument(body).toJson(QJsonDocument::Compact), Account::Code);
    connect(r, &QNetworkReply::finished, this, [this, r]() {
        const Account::Result res = m_account->finish(r, false);
        if (!res.ok) {
            setError(res.error);
            return;
        }
        const QString id = QJsonDocument::fromJson(res.body).object().value(QStringLiteral("id")).toString();
        if (id.isEmpty()) {
            setError(tr("Session created, but no id in the answer"));
            return;
        }
        fetchSessions(true);
        emit sessionCreated(id);
    });
}

// Code sessions take text only: a text file goes into the message as a
// code block.
QString CodeClient::fileAsCodeBlock(const QString &filePath)
{
    const QString path = Util::localPath(filePath);
    const QString name = QFileInfo(path).fileName();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        setError(tr("Cannot read %1").arg(name));
        return QString();
    }
    if (f.size() > 512 * 1024) {
        setError(tr("%1 is too large (max. 512 KB in a Code session)").arg(name));
        return QString();
    }
    const QByteArray data = f.readAll();
    if (data.contains('\0')) {
        setError(tr("%1: only text files can be attached in Code sessions").arg(name));
        return QString();
    }
    setError(QString());
    return QStringLiteral("%1:\n```\n%2\n```").arg(name, QString::fromUtf8(data));
}
