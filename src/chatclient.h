#ifndef CHATCLIENT_H
#define CHATCLIENT_H

#include <QObject>
#include <QPointer>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QVariantList>

class Account;
class ListModel;
class QNetworkReply;
class QTimer;
class Settings;

/*
 * Normal claude.ai chats: the chat list, the open chat (current branch),
 * sending with a streamed answer, attachments.
 *
 * Saved copies (cache) make the list and recently used chats appear at once;
 * claude.ai is asked in the background and only differences are applied.
 */
class ChatClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QObject *conversations READ conversations CONSTANT)
    Q_PROPERTY(QObject *messages READ messages CONSTANT)
    // The answer while it streams in, as message rows (text, thinking, tool
    // calls, results, files), like the finished message.
    Q_PROPERTY(QObject *streamRows READ streamRows CONSTANT)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
    Q_PROPERTY(QString conversationId READ conversationId NOTIFY conversationChanged)
    Q_PROPERTY(QString title READ title NOTIFY conversationChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(qreal progress READ progress NOTIFY loadingChanged)
    Q_PROPERTY(bool sending READ sending NOTIFY sendingChanged)
    Q_PROPERTY(QString streamText READ streamText NOTIFY streamChanged)
    Q_PROPERTY(QString streamStatus READ streamStatus NOTIFY streamChanged)
    Q_PROPERTY(QString streamThinking READ streamThinking NOTIFY streamChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QVariantList attachments READ attachments NOTIFY attachmentsChanged)
    Q_PROPERTY(bool attachmentsReady READ attachmentsReady NOTIFY attachmentsChanged)

public:
    ChatClient(Account *account, Settings *settings, QObject *parent = nullptr);

    QObject *conversations() const;
    QObject *messages() const;
    QObject *streamRows() const;
    QString filter() const { return m_filter; }
    void setFilter(const QString &filter);
    QString conversationId() const { return m_id; }
    QString title() const { return m_title; }
    bool loading() const { return m_loading; }
    qreal progress() const { return m_progress; }
    bool sending() const { return !m_stream.isNull() || m_creating; }
    QString streamText() const { return m_streamText; }
    QString streamStatus() const { return m_streamStatus; }
    QString streamThinking() const { return m_streamThinking; }
    QString error() const { return m_error; }
    QVariantList attachments() const;
    bool attachmentsReady() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void open(const QString &uuid);
    Q_INVOKABLE void reload();
    Q_INVOKABLE void newChat();
    Q_INVOKABLE void send(const QString &text);
    Q_INVOKABLE void stop();
    Q_INVOKABLE void remove(const QString &uuid);
    Q_INVOKABLE void addAttachment(const QString &filePath);
    Q_INVOKABLE void removeAttachment(int index);
    Q_INVOKABLE void markSeen(const QString &uuid);
    Q_INVOKABLE QString titleOf(const QString &uuid) const;
    // Writes what claude.ai sent for the open chat (and its file list) to
    // ~/Downloads/Claude, to find out why something is not shown.
    // Returns the saved paths or an error.
    Q_INVOKABLE QString saveChatData();

signals:
    void filterChanged();
    void conversationChanged();
    void loadingChanged();
    void sendingChanged();
    void streamChanged();
    void errorChanged();
    void attachmentsChanged();
    void answerFinished(const QString &uuid, const QString &title, const QString &text);

private:
    QString orgPath() const;
    void setError(const QString &error);
    void setLoading(bool on);
    void setMessages(const QVariantList &messages);
    void rebuildList();
    void load();
    void loadFiles(const QString &id);
    QVariantList withChatFiles(const QVariantList &rows) const;
    void prefetch();
    void startCompletion(const QString &prompt, const QVariantList &attachments, const QVariantList &files);
    void readStream();
    void handleEvent(const QByteArray &line);
    void generateTitle(const QString &prompt);
    void trackBlock(const QJsonObject &ev);
    QVariantList liveRows() const;
    void updateLive();
    void reset();

    Account *m_account;
    Settings *m_settings;
    ListModel *m_list;
    ListModel *m_messages;
    QVariantList m_all;          // whole chat list, newest first
    QString m_filter;

    QString m_id;
    QString m_title;
    QString m_leaf;              // parent for the next message
    QVariantList m_current;      // messages on screen
    QVariantList m_saved;        // saved copy, shown if loading fails
    QVariantList m_chatFiles;    // file rows from the chat's file list
    QByteArray m_raw;            // last answer of claude.ai for the chat
    QByteArray m_filesRaw;       // and for its file list
    bool m_loading = false;
    qreal m_progress = -1;
    int m_expect = 0;            // a reload after an answer must have this many
    int m_retries = 0;

    QPointer<QNetworkReply> m_stream;
    bool m_creating = false;
    QByteArray m_buffer;
    QString m_streamText;
    QString m_streamStatus;
    QString m_streamThinking;   // Claude's thinking while it streams in
    QJsonArray m_live;           // content blocks of the streaming answer
    QHash<int, QString> m_liveJson;   // tool input JSON as it streams in, by block index
    ListModel *m_streamRows;
    QTimer *m_liveTimer;
    QString m_firstPrompt;       // new chat: for the title
    QString m_error;
    QList<QVariantMap> m_pending;
};

#endif
