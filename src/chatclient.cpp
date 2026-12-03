#include "chatclient.h"
#include "account.h"
#include "listmodel.h"
#include "settings.h"
#include "util.h"

#include <algorithm>
#include <functional>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QHttpMultiPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeDatabase>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrlQuery>
#include <QTimeZone>
#include <QTimer>
#include <QTimer>

namespace {

const QString RootParent = QStringLiteral("00000000-0000-4000-8000-000000000000");
const QString ChatQuery = QStringLiteral("?tree=False&rendering_mode=messages&render_all_tools=true");

QString jstr(const QJsonObject &o, const char *key)
{
    return o.value(QLatin1String(key)).toString();
}

// File content as a Markdown code block (fence longer than any inside).
QString codeBlock(const QString &text, const QString &lang)
{
    QString fence = QStringLiteral("```");
    while (text.contains(fence))
        fence += QLatin1Char('`');
    return fence + lang + QLatin1Char('\n') + text + QLatin1Char('\n') + fence;
}

QString prettyJson(const QJsonValue &v)
{
    if (v.isObject())
        return QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Indented)).trimmed();
    if (v.isArray())
        return QString::fromUtf8(QJsonDocument(v.toArray()).toJson(QJsonDocument::Indented)).trimmed();
    return v.toVariant().toString();
}

// Artifacts and created files are part of the answer: shown as Markdown in
// the bubble. Empty when the tool call is not one of them.
QString documentText(const QJsonObject &block)
{
    const QString name = jstr(block, "name");
    const QJsonObject in = block.value(QStringLiteral("input")).toObject();
    if (name == QLatin1String("artifacts")) {
        const QString cmd = jstr(in, "command");
        const QString title = jstr(in, "title").isEmpty() ? jstr(in, "id") : jstr(in, "title");
        const QString content = jstr(in, "content");
        if ((cmd == QLatin1String("create") || cmd == QLatin1String("rewrite")) && !content.isEmpty()) {
            const QString body = jstr(in, "type") == QLatin1String("text/markdown")
                                 ? content : codeBlock(content, jstr(in, "language"));
            return QStringLiteral("**%1**\n\n%2").arg(title, body);
        }
        return QString();
    }
    if (name == QLatin1String("create_file") && !jstr(in, "file_text").isEmpty()) {
        const QString path = jstr(in, "path");
        const QString file = path.mid(path.lastIndexOf(QLatin1Char('/')) + 1);
        const QString ext = file.mid(file.lastIndexOf(QLatin1Char('.')) + 1);
        const QString text = jstr(in, "file_text");
        return QStringLiteral("**%1**\n\n%2").arg(file, ext == QLatin1String("md") ? text : codeBlock(text, ext));
    }
    return QString();
}

// One-line summary of a tool call ("web_search: sailfish os").
QString toolTitle(const QJsonObject &block)
{
    const QString name = jstr(block, "name");
    const QJsonObject in = block.value(QStringLiteral("input")).toObject();
    static const char *keys[] = { "query", "url", "path", "command", "title", "description", nullptr };
    QString detail;
    for (int i = 0; keys[i] && detail.isEmpty(); ++i)
        detail = jstr(in, keys[i]).simplified();
    return detail.isEmpty() ? name : name + QStringLiteral(": ") + detail;
}

// Text inside a tool result (strings, "text" items, titles of found pages).
QString resultText(const QJsonValue &content)
{
    if (content.isString())
        return content.toString();
    QStringList parts;
    for (const QJsonValue &v : content.toArray()) {
        const QJsonObject o = v.toObject();
        if (!jstr(o, "text").isEmpty())
            parts << jstr(o, "text");
        else if (!jstr(o, "title").isEmpty())
            parts << jstr(o, "title") + (jstr(o, "url").isEmpty() ? QString() : QStringLiteral("\n") + jstr(o, "url"));
    }
    return parts.join(QStringLiteral("\n\n"));
}

// Files Claude made for download (claude.ai shows them as download cards):
// paths under /mnt/user-data/outputs/ in tool calls and tool results.
void collectFiles(const QJsonValue &v, QStringList &files)
{
    if (v.isString()) {
        static const QRegularExpression re(QStringLiteral("/mnt/user-data/outputs/[^\\s\"'<>)\\]]+"));
        QRegularExpressionMatchIterator it = re.globalMatch(v.toString());
        while (it.hasNext()) {
            QString p = it.next().captured(0);
            while (p.endsWith(QLatin1Char('.')) || p.endsWith(QLatin1Char(',')) || p.endsWith(QLatin1Char(':')))
                p.chop(1);
            if (!p.endsWith(QLatin1Char('/')) && !files.contains(p))
                files << p;
        }
    } else if (v.isArray()) {
        for (const QJsonValue &x : v.toArray())
            collectFiles(x, files);
    } else if (v.isObject()) {
        const QJsonObject o = v.toObject();
        for (auto it = o.constBegin(); it != o.constEnd(); ++it)
            collectFiles(it.value(), files);
    }
}

// Rows of one chat message, block by block: text as bubbles (with the
// links it cites), tool calls, tool results and thinking as small rows that
// open on tap. Nothing is left out.
struct Artifact { QString name; QString content; };

// artifacts: each artifact's latest text so far in the chat (updates apply
// their old_str -> new_str to it), so every version can be saved.
QVariantList messageRows(const QJsonObject &m, QHash<QString, Artifact> &artifacts)
{
    const bool human = jstr(m, "sender") == QLatin1String("human");
    const QString bubble = human ? QStringLiteral("user") : QStringLiteral("assistant");
    QVariantList rows;
    QStringList outputs;         // sandbox files (/mnt/user-data/outputs/...)
    QVariantList files;          // file rows, after the message
    QStringList seen;            // their sources
    QStringList written;         // sandbox files offered with their text
    auto addFile = [&](const QString &name, const QString &source, const QString &content) {
        if (name.isEmpty() || seen.contains(source))
            return;
        seen << source;
        files << Util::fileRow(name, source, content);
    };
    const QJsonArray content = m.value(QStringLiteral("content")).toArray();
    for (const QJsonValue &v : content) {
        const QJsonObject block = v.toObject();
        const QString type = jstr(block, "type");
        if (type == QLatin1String("tool_use")) {
            const QJsonObject in = block.value(QStringLiteral("input")).toObject();
            const QString name = jstr(block, "name");
            // Artifacts and created files: saved from the text in the app.
            if (name == QLatin1String("artifacts")) {
                const QString aid = jstr(in, "id");
                Artifact &a = artifacts[aid];
                const QString title = jstr(in, "title").isEmpty() ? (a.name.isEmpty() ? aid : QString()) : jstr(in, "title");
                if (!title.isEmpty())
                    a.name = Util::artifactFileName(title, jstr(in, "type"), jstr(in, "language"));
                if (!jstr(in, "content").isEmpty())
                    a.content = jstr(in, "content");
                else if (jstr(in, "command") == QLatin1String("update") && !jstr(in, "old_str").isEmpty())
                    a.content.replace(jstr(in, "old_str"), jstr(in, "new_str"));
                if (!a.content.isEmpty())
                    addFile(a.name, QStringLiteral("inline:artifact/") + aid + QLatin1Char('/') + jstr(block, "id"),
                            a.content);
            } else if (name == QLatin1String("create_file") && !jstr(in, "file_text").isEmpty()) {
                const QString path = jstr(in, "path");
                addFile(path.mid(path.lastIndexOf(QLatin1Char('/')) + 1), QStringLiteral("inline:") + path,
                        jstr(in, "file_text"));
                written << path;
            }
            collectFiles(block.value(QStringLiteral("input")), outputs);
        } else if (type == QLatin1String("tool_result")) {
            collectFiles(block.value(QStringLiteral("content")), outputs);
        } else if (type == QLatin1String("text")) {
            collectFiles(block.value(QStringLiteral("text")), outputs);
        }
        Util::fileLinks(block.toVariantMap(), files, seen);
        if (type == QLatin1String("text")) {
            if (!jstr(block, "text").trimmed().isEmpty())
                rows << Util::row(bubble, jstr(block, "text"), QString(), QString(),
                                  Util::collectLinks(block.value(QStringLiteral("citations")).toVariant()));
        } else if (type == QLatin1String("tool_use")) {
            const QString doc = documentText(block);
            if (!doc.isEmpty())
                rows << Util::row(bubble, doc);
            else
                rows << Util::row(QStringLiteral("tool"), QString(), toolTitle(block),
                                  Util::clip(prettyJson(block.value(QStringLiteral("input")))),
                                  Util::collectLinks(block.value(QStringLiteral("input")).toVariant()));
        } else if (type == QLatin1String("tool_result")) {
            const QJsonValue c = block.value(QStringLiteral("content"));
            const QString text = resultText(c);
            const QString name = jstr(block, "name");
            QString title = Util::firstLine(text);
            if (block.value(QStringLiteral("is_error")).toBool())
                title = ChatClient::tr("Error: %1").arg(title);
            else if (!name.isEmpty())
                title = name + (title.isEmpty() ? QString() : QStringLiteral(": ") + title);
            rows << Util::row(QStringLiteral("result"), QString(), title.isEmpty() ? ChatClient::tr("Result") : title,
                              Util::clip(text), Util::collectLinks(c.toVariant()));
        } else if (type == QLatin1String("thinking")) {
            const QString t = jstr(block, "thinking");
            if (!t.trimmed().isEmpty())
                rows << Util::row(QStringLiteral("thinking"), QString(), ChatClient::tr("Thought process"), Util::clip(t, 20000));
        }
    }
    // Files Claude made in the sandbox: fetched from the chat.
    for (const QString &path : outputs)
        if (!written.contains(path))
            addFile(path.mid(path.lastIndexOf(QLatin1Char('/')) + 1), QStringLiteral("wiggle:") + path, QString());
    if (rows.isEmpty() && !jstr(m, "text").trimmed().isEmpty())
        rows << Util::row(bubble, jstr(m, "text"));
    // Your uploads: pasted text from the app, files and images from claude.ai.
    for (const QJsonValue &v : m.value(QStringLiteral("attachments")).toArray()) {
        const QJsonObject a = v.toObject();
        const QString text = jstr(a, "extracted_content");
        if (text.isEmpty())
            continue;
        addFile(jstr(a, "file_name").isEmpty() ? ChatClient::tr("Pasted text.txt") : jstr(a, "file_name"),
                QStringLiteral("inline:attachment/") + jstr(a, "id") + QLatin1Char('/') + jstr(a, "file_name"), text);
    }
    for (const char *key : { "files", "files_v2" }) {
        for (const QJsonValue &v : m.value(QLatin1String(key)).toArray()) {
            const QJsonObject f = v.toObject();
            QString url = f.value(QStringLiteral("document_asset")).toObject().value(QStringLiteral("url")).toString();
            if (url.isEmpty())
                url = f.value(QStringLiteral("preview_asset")).toObject().value(QStringLiteral("url")).toString();
            if (url.isEmpty())
                url = jstr(f, "preview_url");
            if (url.isEmpty())
                url = jstr(f, "url");
            if (url.isEmpty())
                url = jstr(f, "thumbnail_url");
            if (url.isEmpty() && !jstr(f, "file_uuid").isEmpty())
                url = QStringLiteral("/api/%1/files/%2/contents").arg(QStringLiteral("{org}"), jstr(f, "file_uuid"));
            if (url.isEmpty())
                continue;
            addFile(jstr(f, "file_name"), url.startsWith(QLatin1String("http")) ? QStringLiteral("url:") + url
                                                                                  : QStringLiteral("api:") + url, QString());
        }
    }
    rows += files;
    for (int i = 0; i < rows.size(); ++i) {
        QVariantMap r = rows.at(i).toMap();
        r[QStringLiteral("uuid")] = jstr(m, "uuid");
        rows[i] = r;
    }
    return rows;
}

QVariantMap message(bool fromUser, const QString &text)
{
    QVariantMap m = Util::row(fromUser ? QStringLiteral("user") : QStringLiteral("assistant"), text);
    m[QStringLiteral("uuid")] = QString();
    return m;
}

// The current branch (leaf back to the root) as the saved-copy map
// { name, leaf, updatedAt, messages }.
QVariantMap chatCopy(const QJsonObject &conv)
{
    QString leaf = jstr(conv, "current_leaf_message_uuid");
    QHash<QString, QJsonObject> byId;
    QList<QJsonObject> ordered;
    for (const QJsonValue &v : conv.value(QStringLiteral("chat_messages")).toArray()) {
        const QJsonObject m = v.toObject();
        byId.insert(jstr(m, "uuid"), m);
        ordered << m;
    }
    QList<QJsonObject> branch;
    if (!leaf.isEmpty() && byId.contains(leaf)) {
        QString cur = leaf;
        while (byId.contains(cur) && branch.size() <= byId.size()) {
            const QJsonObject m = byId.value(cur);
            branch.prepend(m);
            cur = jstr(m, "parent_message_uuid");
        }
    } else {
        std::sort(ordered.begin(), ordered.end(), [](const QJsonObject &a, const QJsonObject &b) {
            return a.value(QStringLiteral("index")).toInt() < b.value(QStringLiteral("index")).toInt();
        });
        branch = ordered;
        if (!branch.isEmpty())
            leaf = jstr(branch.last(), "uuid");
    }
    QVariantList messages;
    QHash<QString, Artifact> artifacts;
    for (const QJsonObject &m : branch)
        messages += messageRows(m, artifacts);
    QVariantMap copy;
    copy[QStringLiteral("name")] = jstr(conv, "name");
    copy[QStringLiteral("leaf")] = leaf;
    copy[QStringLiteral("updatedAt")] = jstr(conv, "updated_at");
    copy[QStringLiteral("messages")] = messages;
    return copy;
}

// What Claude is doing while no text comes (tools, thinking).
QString toolStatus(const QString &name)
{
    if (name == QLatin1String("web_search"))
        return ChatClient::tr("Searching the web...");
    if (name == QLatin1String("web_fetch"))
        return ChatClient::tr("Reading a web page...");
    if (name == QLatin1String("artifacts") || name == QLatin1String("create_file"))
        return ChatClient::tr("Writing a document...");
    if (name.contains(QLatin1String("search")))
        return ChatClient::tr("Searching...");
    return ChatClient::tr("Using %1...").arg(name);
}

} // namespace

ChatClient::ChatClient(Account *account, Settings *settings, QObject *parent)
    : QObject(parent), m_account(account), m_settings(settings)
{
    m_list = new ListModel({ QStringLiteral("uuid"), QStringLiteral("name"), QStringLiteral("updatedAt"),
                             QStringLiteral("unseen") }, QStringLiteral("uuid"), this);
    m_messages = new ListModel({ QStringLiteral("uuid"), QStringLiteral("kind"), QStringLiteral("fromUser"),
                                 QStringLiteral("text"), QStringLiteral("title"), QStringLiteral("detail"),
                                 QStringLiteral("links") }, QString(), this);
    m_streamRows = new ListModel({ QStringLiteral("uuid"), QStringLiteral("kind"), QStringLiteral("fromUser"),
                                 QStringLiteral("text"), QStringLiteral("title"), QStringLiteral("detail"),
                                 QStringLiteral("links") }, QString(), this);
    m_liveTimer = new QTimer(this);
    m_liveTimer->setSingleShot(true);
    m_liveTimer->setInterval(150);   // redrawn at most ~6 times a second
    connect(m_liveTimer, &QTimer::timeout, this, &ChatClient::updateLive);

    connect(m_settings, &Settings::seenChanged, this, &ChatClient::rebuildList);
    connect(m_account, &Account::loggedInChanged, this, [this]() {
        if (m_account->loggedIn())
            refresh();
    });
    connect(m_account, &Account::loggedOut, this, &ChatClient::reset);
}

QObject *ChatClient::conversations() const { return m_list; }
QObject *ChatClient::messages() const { return m_messages; }

QObject *ChatClient::streamRows() const
{
    return m_streamRows;
}

QVariantList ChatClient::liveRows() const
{
    QJsonObject m;
    m[QStringLiteral("sender")] = QStringLiteral("assistant");
    m[QStringLiteral("content")] = m_live;
    QHash<QString, Artifact> artifacts;
    return messageRows(m, artifacts);
}

void ChatClient::updateLive()
{
    m_streamRows->setItems(liveRows());
}

QString ChatClient::orgPath() const
{
    return QStringLiteral("/api/organizations/") + m_account->org();
}

void ChatClient::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}

void ChatClient::setLoading(bool on)
{
    if (m_loading == on && m_progress < 0)
        return;
    m_loading = on;
    m_progress = -1;
    emit loadingChanged();
}

void ChatClient::setMessages(const QVariantList &messages)
{
    m_current = messages;
    m_messages->setItems(messages);
}

void ChatClient::reset()
{
    stop();
    m_all.clear();
    m_pending.clear();
    m_id.clear();
    m_title.clear();
    m_leaf.clear();
    m_chatFiles.clear();
    setMessages(QVariantList());
    rebuildList();
    setError(QString());
    emit attachmentsChanged();
    emit conversationChanged();
}

void ChatClient::setFilter(const QString &filter)
{
    if (filter == m_filter)
        return;
    m_filter = filter;
    emit filterChanged();
    rebuildList();
}

// Shown list: filtered by name, with the "unseen" marker.
void ChatClient::rebuildList()
{
    const QString f = m_filter.trimmed();
    QVariantList shown;
    for (const QVariant &v : m_all) {
        QVariantMap c = v.toMap();
        if (!f.isEmpty() && !c.value(QStringLiteral("name")).toString().contains(f, Qt::CaseInsensitive))
            continue;
        const QString id = c.value(QStringLiteral("uuid")).toString();
        c[QStringLiteral("unseen")] = m_settings->isUnseen(id, c.value(QStringLiteral("updatedAt")).toString());
        shown << c;
    }
    m_list->setItems(shown);
}

QString ChatClient::titleOf(const QString &uuid) const
{
    for (const QVariant &v : m_all)
        if (v.toMap().value(QStringLiteral("uuid")).toString() == uuid)
            return v.toMap().value(QStringLiteral("name")).toString();
    return QString();
}

void ChatClient::markSeen(const QString &uuid)
{
    for (const QVariant &v : m_all) {
        const QVariantMap c = v.toMap();
        if (c.value(QStringLiteral("uuid")).toString() == uuid)
            m_settings->markSeen(uuid, c.value(QStringLiteral("updatedAt")).toString());
    }
}

void ChatClient::refresh()
{
    if (m_account->org().isEmpty())
        return;
    const QString listName = QStringLiteral("list-") + m_account->org();
    if (m_all.isEmpty()) {
        m_all = Util::readCache(listName).toList();
        rebuildList();
    }
    QNetworkReply *r = m_account->get(orgPath() + QStringLiteral("/chat_conversations?limit=100"));
    connect(r, &QNetworkReply::finished, this, [this, r, listName]() {
        const Account::Result res = m_account->finish(r);
        if (!res.ok) {
            setError(res.error);
            return;
        }
        setError(QString());
        QVariantList fresh;
        for (const QJsonValue &v : QJsonDocument::fromJson(res.body).array()) {
            const QJsonObject c = v.toObject();
            QVariantMap m;
            m[QStringLiteral("uuid")] = jstr(c, "uuid");
            m[QStringLiteral("name")] = jstr(c, "name");
            m[QStringLiteral("updatedAt")] = jstr(c, "updated_at");
            fresh << m;
        }
        Util::sortByUpdated(fresh);
        m_settings->remember(fresh, QStringLiteral("uuid"));
        if (fresh != m_all) {
            m_all = fresh;
            Util::writeCache(listName, m_all);
        }
        if (!m_id.isEmpty())
            markSeen(m_id);   // the chat on screen counts as seen
        rebuildList();
        prefetch();
    });
}

// The newest chats are loaded in the background into their saved copies, so
// opening one shows it at once.
void ChatClient::prefetch()
{
    for (int i = 0; i < qMin(4, m_all.size()); ++i) {
        const QVariantMap c = m_all.at(i).toMap();
        const QString id = c.value(QStringLiteral("uuid")).toString();
        if (id.isEmpty() || id == m_id)
            continue;
        if (Util::readCache(QStringLiteral("chat-") + id).toMap().value(QStringLiteral("updatedAt"))
                == c.value(QStringLiteral("updatedAt")))
            continue;
        QNetworkReply *r = m_account->get(orgPath() + QStringLiteral("/chat_conversations/") + id + ChatQuery,
                                          Account::Web, false);
        connect(r, &QNetworkReply::finished, this, [this, r, id]() {
            const Account::Result res = m_account->finish(r);
            if (res.ok)
                Util::writeCache(QStringLiteral("chat-") + id, chatCopy(QJsonDocument::fromJson(res.body).object()));
        });
    }
}

void ChatClient::open(const QString &uuid)
{
    stop();
    m_id = uuid;
    m_title = titleOf(uuid);
    m_leaf.clear();
    m_chatFiles.clear();
    m_raw.clear();
    m_filesRaw.clear();
    m_expect = 0;
    setError(QString());
    markSeen(uuid);

    QString listUpdated;
    for (const QVariant &v : m_all)
        if (v.toMap().value(QStringLiteral("uuid")).toString() == uuid)
            listUpdated = v.toMap().value(QStringLiteral("updatedAt")).toString();

    // Saved copy: shown at once when it is as new as the list says (the
    // check with claude.ai runs in the background), else only if loading fails.
    const QVariantMap saved = Util::readCache(QStringLiteral("chat-") + uuid).toMap();
    m_saved = saved.value(QStringLiteral("messages")).toList();
    if (!saved.isEmpty()) {
        m_leaf = saved.value(QStringLiteral("leaf")).toString();
        if (m_title.isEmpty())
            m_title = saved.value(QStringLiteral("name")).toString();
    }
    const bool current = !m_saved.isEmpty() && !listUpdated.isEmpty()
                         && saved.value(QStringLiteral("updatedAt")).toString() == listUpdated;
    setMessages(current ? m_saved : QVariantList());
    emit conversationChanged();
    setLoading(!current);
    load();
}

void ChatClient::reload()
{
    if (!m_id.isEmpty() && !sending())
        load();
}

void ChatClient::newChat()
{
    stop();
    m_id.clear();
    m_title.clear();
    m_leaf.clear();
    m_saved.clear();
    setError(QString());
    setMessages(QVariantList());
    setLoading(false);
    emit conversationChanged();
}

void ChatClient::load()
{
    if (m_id.isEmpty())
        return;
    const QString id = m_id;
    QNetworkReply *r = m_account->get(orgPath() + QStringLiteral("/chat_conversations/") + id + ChatQuery);
    if (m_loading) {
        connect(r, &QNetworkReply::downloadProgress, this, [this, id](qint64 got, qint64 total) {
            if (id != m_id || !m_loading)
                return;
            m_progress = total > 0 ? qreal(got) / qreal(total) : -1;
            emit loadingChanged();
        });
    }
    connect(r, &QNetworkReply::finished, this, [this, r, id]() {
        const Account::Result res = m_account->finish(r);
        if (id != m_id)
            return;
        if (!res.ok) {
            setError(res.error);
            if (m_current.isEmpty() && !m_saved.isEmpty())
                setMessages(m_saved);   // offline: last known state
            setLoading(false);
            return;
        }
        m_raw = res.body;
        const QVariantMap copy = chatCopy(QJsonDocument::fromJson(res.body).object());
        const QVariantList fresh = withChatFiles(copy.value(QStringLiteral("messages")).toList());
        // Just answered, but claude.ai has not stored the answer yet: keep
        // what is on screen and ask again shortly (else the answer vanishes).
        if (m_expect > 0 && fresh.size() < m_expect && m_retries < 5) {
            ++m_retries;
            setLoading(false);
            QTimer::singleShot(1500, this, [this, id]() {
                if (id == m_id && !sending())
                    load();
            });
            return;
        }
        m_expect = 0;
        m_retries = 0;
        m_title = copy.value(QStringLiteral("name")).toString();
        m_leaf = copy.value(QStringLiteral("leaf")).toString();
        Util::writeCache(QStringLiteral("chat-") + id, copy);
        emit conversationChanged();
        setMessages(fresh);
        setLoading(false);
        loadFiles(id);
    });
}

// All files of the chat, as the files panel of the web client lists them
// (endpoint not verified; if it fails, only the files found in the
// messages are shown). Missing ones are added as Download buttons.
void ChatClient::loadFiles(const QString &id)
{
    QNetworkReply *r = m_account->get(orgPath() + QStringLiteral("/conversations/") + id
                                      + QStringLiteral("/wiggle/list-files"), Account::Web, false);
    connect(r, &QNetworkReply::finished, this, [this, r, id]() {
        const Account::Result res = m_account->finish(r, false);
        if (id != m_id)
            return;
        m_filesRaw = res.ok ? res.body : res.error.toUtf8() + "\n" + res.body;
        if (!res.ok)
            return;
        // Any path in the answer: strings under /mnt/user-data/outputs and
        // objects with a "path".
        QStringList paths;
        std::function<void(const QJsonValue &)> walk = [&](const QJsonValue &v) {
            if (v.isArray()) {
                for (const QJsonValue &x : v.toArray())
                    walk(x);
            } else if (v.isObject()) {
                const QJsonObject o = v.toObject();
                QString p = jstr(o, "path");
                if (p.isEmpty())
                    p = jstr(o, "file_path");
                if (!p.isEmpty() && !p.endsWith(QLatin1Char('/')) && !paths.contains(p)
                    && jstr(o, "type") != QLatin1String("directory") && !o.value(QStringLiteral("is_dir")).toBool())
                    paths << p;
                for (auto it = o.constBegin(); it != o.constEnd(); ++it)
                    walk(it.value());
            } else if (v.isString()) {
                collectFiles(v, paths);
            }
        };
        const QJsonDocument doc = QJsonDocument::fromJson(res.body);
        walk(doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object()));
        QVariantList files;
        for (const QString &p : paths)
            files << Util::fileRow(p.mid(p.lastIndexOf(QLatin1Char('/')) + 1), QStringLiteral("wiggle:") + p);
        m_chatFiles = files;
        if (!sending())
            setMessages(withChatFiles(m_current));
    });
}

// rows plus the chat's files not already in them (by file name, so a file
// found in a message is not shown twice).
QVariantList ChatClient::withChatFiles(const QVariantList &rows) const
{
    QStringList names;
    for (const QVariant &v : rows) {
        const QVariantMap r = v.toMap();
        if (r.value(QStringLiteral("kind")).toString() == QLatin1String("file"))
            names << r.value(QStringLiteral("title")).toString();
    }
    QVariantList out = rows;
    for (const QVariant &v : m_chatFiles)
        if (!names.contains(v.toMap().value(QStringLiteral("title")).toString()))
            out << v;
    return out;
}

QString ChatClient::saveChatData()
{
    if (m_id.isEmpty() || m_raw.isEmpty())
        return tr("Open a chat first");
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + QStringLiteral("/Claude");
    QDir().mkpath(dir);
    const QString chat = dir + QStringLiteral("/chat-") + m_id + QStringLiteral(".json");
    const QString files = dir + QStringLiteral("/chat-") + m_id + QStringLiteral("-files.txt");
    QFile a(chat);
    QFile b(files);
    if (!a.open(QIODevice::WriteOnly) || a.write(m_raw) != m_raw.size()
        || !b.open(QIODevice::WriteOnly) || b.write(m_filesRaw) != m_filesRaw.size())
        return tr("Cannot save %1").arg(dir);
    return tr("Saved: %1").arg(chat + QStringLiteral(", ") + files);
}

QVariantList ChatClient::attachments() const
{
    QVariantList list;
    for (const QVariantMap &a : m_pending) {
        QVariantMap m;
        m[QStringLiteral("name")] = a.value(QStringLiteral("name"));
        m[QStringLiteral("uploading")] = a.value(QStringLiteral("uploading")).toBool();
        m[QStringLiteral("error")] = a.value(QStringLiteral("error")).toString();
        list << m;
    }
    return list;
}

bool ChatClient::attachmentsReady() const
{
    for (const QVariantMap &a : m_pending)
        if (a.value(QStringLiteral("uploading")).toBool() || !a.value(QStringLiteral("error")).toString().isEmpty())
            return false;
    return true;
}

void ChatClient::removeAttachment(int index)
{
    if (index < 0 || index >= m_pending.size())
        return;
    m_pending.removeAt(index);
    emit attachmentsChanged();
}

// Text files (by MIME type or a known source extension, up to 2 MB) go
// inline. Images and PDFs are uploaded to claude.ai first.
void ChatClient::addAttachment(const QString &filePath)
{
    const QString path = Util::localPath(filePath);
    const QFileInfo info(path);
    if (!info.isFile()) {
        setError(tr("File not found: %1").arg(path));
        return;
    }
    const QMimeType mime = QMimeDatabase().mimeTypeForFile(info);
    static const QStringList textExt = {
        QStringLiteral("txt"), QStringLiteral("md"), QStringLiteral("csv"), QStringLiteral("json"),
        QStringLiteral("xml"), QStringLiteral("yaml"), QStringLiteral("yml"), QStringLiteral("ini"),
        QStringLiteral("log"), QStringLiteral("qml"), QStringLiteral("js"), QStringLiteral("ts"),
        QStringLiteral("py"), QStringLiteral("c"), QStringLiteral("cpp"), QStringLiteral("h"),
        QStringLiteral("hpp"), QStringLiteral("java"), QStringLiteral("kt"), QStringLiteral("go"),
        QStringLiteral("rs"), QStringLiteral("sh"), QStringLiteral("html"), QStringLiteral("css"),
        QStringLiteral("sql"), QStringLiteral("pro"), QStringLiteral("spec"), QStringLiteral("conf") };
    const bool isText = mime.inherits(QStringLiteral("text/plain")) || textExt.contains(info.suffix().toLower());

    QVariantMap a;
    a[QStringLiteral("name")] = info.fileName();
    a[QStringLiteral("mime")] = mime.name();
    a[QStringLiteral("size")] = info.size();
    setError(QString());

    if (isText) {
        if (info.size() > 2 * 1024 * 1024) {
            setError(tr("%1 is too large (max. 2 MB for text)").arg(info.fileName()));
            return;
        }
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            setError(tr("Cannot read %1").arg(info.fileName()));
            return;
        }
        a[QStringLiteral("kind")] = QStringLiteral("text");
        a[QStringLiteral("content")] = QString::fromUtf8(f.readAll());
        m_pending << a;
        emit attachmentsChanged();
        return;
    }

    if (!mime.name().startsWith(QLatin1String("image/")) && mime.name() != QLatin1String("application/pdf")) {
        setError(tr("%1: only text files, images and PDFs can be attached").arg(info.fileName()));
        return;
    }
    if (info.size() > 30 * 1024 * 1024) {
        setError(tr("%1 is too large (max. 30 MB)").arg(info.fileName()));
        return;
    }
    QFile *file = new QFile(path);
    if (!file->open(QIODevice::ReadOnly)) {
        delete file;
        setError(tr("Cannot read %1").arg(info.fileName()));
        return;
    }
    const QString key = Util::newUuid();
    a[QStringLiteral("kind")] = QStringLiteral("file");
    a[QStringLiteral("key")] = key;
    a[QStringLiteral("uploading")] = true;
    m_pending << a;
    emit attachmentsChanged();

    QHttpMultiPart *multi = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QHttpPart part;
    part.setHeader(QNetworkRequest::ContentTypeHeader, mime.name());
    part.setHeader(QNetworkRequest::ContentDispositionHeader,
                   QStringLiteral("form-data; name=\"file\"; filename=\"%1\"").arg(info.fileName()));
    part.setBodyDevice(file);
    file->setParent(multi);
    multi->append(part);

    QNetworkReply *r = m_account->nam()->post(
        m_account->request(QStringLiteral("/api/") + m_account->org() + QStringLiteral("/upload")), multi);
    multi->setParent(r);
    m_account->track(r);
    connect(r, &QNetworkReply::finished, this, [this, r, key]() {
        const Account::Result res = m_account->finish(r);
        const QString uuid = QJsonDocument::fromJson(res.body).object().value(QStringLiteral("file_uuid")).toString();
        for (QVariantMap &a : m_pending) {
            if (a.value(QStringLiteral("key")).toString() != key)
                continue;
            a[QStringLiteral("uploading")] = false;
            if (res.ok && !uuid.isEmpty())
                a[QStringLiteral("uuid")] = uuid;
            else
                a[QStringLiteral("error")] = tr("upload failed: %1").arg(res.ok ? tr("no file id") : res.error);
        }
        emit attachmentsChanged();
    });
}

void ChatClient::send(const QString &text)
{
    const QString prompt = text.trimmed();
    if ((prompt.isEmpty() && m_pending.isEmpty()) || m_account->org().isEmpty() || sending() || !attachmentsReady())
        return;
    setError(QString());

    // Text files go as "attachments" (content inline), uploads as "files".
    QVariantList attachments, files;
    QStringList names;
    for (const QVariantMap &a : m_pending) {
        names << a.value(QStringLiteral("name")).toString();
        if (a.value(QStringLiteral("kind")).toString() == QLatin1String("text")) {
            QVariantMap att;
            att[QStringLiteral("file_name")] = a.value(QStringLiteral("name"));
            att[QStringLiteral("file_type")] = a.value(QStringLiteral("mime"));
            att[QStringLiteral("file_size")] = a.value(QStringLiteral("size"));
            att[QStringLiteral("extracted_content")] = a.value(QStringLiteral("content"));
            attachments << att;
        } else {
            files << a.value(QStringLiteral("uuid"));
        }
    }
    m_pending.clear();
    emit attachmentsChanged();

    QString shown = prompt;
    if (!names.isEmpty())
        shown = (prompt + QStringLiteral("\n\n") + tr("Attached: %1").arg(names.join(QStringLiteral(", ")))).trimmed();
    QVariantList list = m_current;
    list << message(true, shown);
    setMessages(list);

    if (!m_id.isEmpty()) {
        startCompletion(prompt, attachments, files);
        return;
    }

    // New chat: create it first.
    m_creating = true;
    emit sendingChanged();
    QJsonObject body;
    body[QStringLiteral("uuid")] = Util::newUuid();
    body[QStringLiteral("name")] = QString();
    QNetworkReply *r = m_account->post(orgPath() + QStringLiteral("/chat_conversations"),
                                       QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(r, &QNetworkReply::finished, this, [this, r, prompt, attachments, files]() {
        const Account::Result res = m_account->finish(r);
        m_creating = false;
        if (!res.ok) {
            setError(res.error);
            QVariantList list = m_current;
            if (!list.isEmpty())
                list.removeLast();
            setMessages(list);
            emit sendingChanged();
            return;
        }
        m_id = QJsonDocument::fromJson(res.body).object().value(QStringLiteral("uuid")).toString();
        m_leaf.clear();
        m_firstPrompt = prompt.isEmpty() ? tr("Files") : prompt;
        emit conversationChanged();
        startCompletion(prompt, attachments, files);
    });
}

void ChatClient::startCompletion(const QString &prompt, const QVariantList &attachments, const QVariantList &files)
{
    QJsonObject body;
    body[QStringLiteral("prompt")] = prompt;
    body[QStringLiteral("parent_message_uuid")] = m_leaf.isEmpty() ? RootParent : m_leaf;
    body[QStringLiteral("timezone")] = QString::fromUtf8(QTimeZone::systemTimeZoneId());
    body[QStringLiteral("attachments")] = QJsonArray::fromVariantList(attachments);
    body[QStringLiteral("files")] = QJsonArray::fromVariantList(files);
    body[QStringLiteral("sync_sources")] = QJsonArray();
    body[QStringLiteral("rendering_mode")] = QStringLiteral("messages");

    QNetworkRequest req = m_account->request(orgPath() + QStringLiteral("/chat_conversations/") + m_id
                                             + QStringLiteral("/completion"), Account::Web, true);
    req.setRawHeader("Accept", "text/event-stream");

    m_buffer.clear();
    m_streamText.clear();
    m_streamStatus.clear();
    m_streamThinking.clear();
    m_live = QJsonArray();
    m_liveJson.clear();
    m_streamRows->setItems(QVariantList());
    emit streamChanged();
    QNetworkReply *r = m_account->postRequest(req, QJsonDocument(body).toJson(QJsonDocument::Compact), false);
    m_stream = r;
    emit sendingChanged();

    const QString id = m_id;
    connect(r, &QNetworkReply::readyRead, this, [this, r]() {
        if (r == m_stream)
            readStream();
    });
    connect(r, &QNetworkReply::finished, this, [this, r, id]() {
        const bool current = (r == m_stream);
        if (current) {
            readStream();
            if (!m_buffer.trimmed().isEmpty())
                handleEvent(m_buffer);
            m_buffer.clear();
        }
        const bool aborted = r->error() == QNetworkReply::OperationCanceledError;
        const Account::Result res = m_account->finish(r);
        if (!current)
            return;
        m_stream.clear();
        if (!res.ok && !aborted)
            setError(res.error);

        const QString answer = m_streamText;
        const QVariantList rows = liveRows();
        m_streamText.clear();
        m_streamStatus.clear();
        m_streamThinking.clear();
        m_live = QJsonArray();
        m_liveJson.clear();
        m_liveTimer->stop();
        m_streamRows->setItems(QVariantList());
        if (!rows.isEmpty()) {
            setMessages(m_current + rows);
        }
        if (!answer.isEmpty()) {
            if (!aborted)
                emit answerFinished(id, m_title, answer);
            m_account->refreshUsage();
        }
        emit streamChanged();
        emit sendingChanged();

        if (!m_firstPrompt.isEmpty() && !aborted)
            generateTitle(m_firstPrompt);
        m_firstPrompt.clear();
        // Reload for the real message ids (the parent of the next message).
        m_expect = rows.isEmpty() ? 0 : m_current.size();
        m_retries = 0;
        load();
        refresh();
    });
}

void ChatClient::readStream()
{
    if (m_stream.isNull())
        return;
    m_buffer += m_stream->readAll();
    int nl;
    while ((nl = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(nl);
        m_buffer.remove(0, nl + 1);
        handleEvent(line);
    }
}

// One server-sent-events line: text deltas (current format and the older
// {"completion": ...}), what Claude is doing (tools, thinking), errors.
void ChatClient::handleEvent(const QByteArray &rawLine)
{
    const QByteArray line = rawLine.trimmed();
    if (!line.startsWith("data:"))
        return;
    const QJsonObject ev = QJsonDocument::fromJson(line.mid(5).trimmed()).object();
    if (ev.isEmpty())
        return;

    const QString type = jstr(ev, "type");
    trackBlock(ev);
    QString add;
    QString thinking;
    QString status = m_streamStatus;
    if (type == QLatin1String("content_block_start")) {
        const QJsonObject block = ev.value(QStringLiteral("content_block")).toObject();
        const QString bt = jstr(block, "type");
        if (bt == QLatin1String("tool_use"))
            status = toolStatus(jstr(block, "name"));
        else if (bt == QLatin1String("thinking")) {
            status = tr("Thinking...");
            if (!m_streamThinking.isEmpty())
                thinking = QStringLiteral("\n\n");
        }
        else if (bt == QLatin1String("text") && !m_streamText.isEmpty())
            add = QStringLiteral("\n\n");   // next text block of the same answer
    } else if (type == QLatin1String("content_block_delta")) {
        const QJsonObject delta = ev.value(QStringLiteral("delta")).toObject();
        if (jstr(delta, "type") == QLatin1String("text_delta")) {
            add += jstr(delta, "text");
            status.clear();
        } else if (jstr(delta, "type") == QLatin1String("thinking_delta")) {
            thinking += jstr(delta, "thinking");
        }
    } else if (ev.contains(QStringLiteral("completion"))) {
        add = jstr(ev, "completion");
        status.clear();
    } else if (type == QLatin1String("error") || ev.contains(QStringLiteral("error"))) {
        const QJsonValue e = ev.value(QStringLiteral("error"));
        setError(e.isObject() ? e.toObject().value(QStringLiteral("message")).toString() : e.toString());
    }
    if (add.trimmed().isEmpty() && !add.isEmpty() && m_streamText.isEmpty())
        add.clear();
    if (!add.isEmpty() || !thinking.isEmpty() || status != m_streamStatus) {
        m_streamThinking += thinking;
        m_streamText += add;
        m_streamStatus = status;
        emit streamChanged();
    }
}

// The streaming answer as content blocks, the same as in the finished
// message, so it is shown the same way (see liveRows).
void ChatClient::trackBlock(const QJsonObject &ev)
{
    const QString type = jstr(ev, "type");
    const int index = ev.value(QStringLiteral("index")).toInt(-1);
    auto find = [this, index]() -> int {
        for (int i = m_live.size() - 1; i >= 0; --i)
            if (m_live.at(i).toObject().value(QStringLiteral("_index")).toInt(-2) == index)
                return i;
        return m_live.isEmpty() || index >= 0 ? -1 : m_live.size() - 1;
    };
    if (type == QLatin1String("content_block_start")) {
        QJsonObject block = ev.value(QStringLiteral("content_block")).toObject();
        block[QStringLiteral("_index")] = index;
        m_live.append(block);
    } else if (type == QLatin1String("content_block_delta")) {
        const int i = find();
        if (i < 0)
            return;
        QJsonObject block = m_live.at(i).toObject();
        const QJsonObject delta = ev.value(QStringLiteral("delta")).toObject();
        const QString dt = jstr(delta, "type");
        if (dt == QLatin1String("text_delta")) {
            block[QStringLiteral("text")] = jstr(block, "text") + jstr(delta, "text");
        } else if (dt == QLatin1String("thinking_delta")) {
            block[QStringLiteral("thinking")] = jstr(block, "thinking") + jstr(delta, "thinking");
        } else if (dt == QLatin1String("input_json_delta")) {
            QString &json = m_liveJson[index];
            json += jstr(delta, "partial_json");
            const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
            if (doc.isObject())
                block[QStringLiteral("input")] = doc.object();
        } else {
            return;
        }
        m_live[i] = block;
    } else if (type == QLatin1String("content_block_stop")) {
        const int i = find();
        if (i < 0 || !m_liveJson.contains(index))
            return;
        QJsonObject block = m_live.at(i).toObject();
        const QJsonDocument doc = QJsonDocument::fromJson(m_liveJson.value(index).toUtf8());
        if (doc.isObject())
            block[QStringLiteral("input")] = doc.object();
        m_live[i] = block;
    } else {
        return;
    }
    if (!m_liveTimer->isActive())
        m_liveTimer->start();
}

// claude.ai generates the title of a new chat (best effort).
void ChatClient::generateTitle(const QString &prompt)
{
    QJsonObject body;
    body[QStringLiteral("message_content")] = prompt;
    body[QStringLiteral("recent_titles")] = QJsonArray();
    QNetworkReply *r = m_account->post(orgPath() + QStringLiteral("/chat_conversations/") + m_id
                                       + QStringLiteral("/title"),
                                       QJsonDocument(body).toJson(QJsonDocument::Compact), Account::Web, false);
    connect(r, &QNetworkReply::finished, this, [this, r]() {
        if (m_account->finish(r).ok)
            refresh();
    });
}

void ChatClient::stop()
{
    if (!m_stream.isNull())
        m_stream->abort();
}

void ChatClient::remove(const QString &uuid)
{
    if (m_account->org().isEmpty() || uuid.isEmpty())
        return;
    QNetworkReply *r = m_account->remove(orgPath() + QStringLiteral("/chat_conversations/") + uuid);
    connect(r, &QNetworkReply::finished, this, [this, r, uuid]() {
        const Account::Result res = m_account->finish(r);
        if (!res.ok) {
            setError(res.error);
            return;
        }
        if (uuid == m_id)
            newChat();
        refresh();
    });
}
