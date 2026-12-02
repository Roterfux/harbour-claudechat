#ifndef DOWNLOADS_H
#define DOWNLOADS_H

#include <QObject>
#include <QString>

class Account;

/*
 * Saves every kind of file shown in chats and Code sessions to
 * ~/Downloads/Claude and reports the result (the row then opens it).
 *
 * source (the "detail" of a "file" row):
 *   "wiggle:<path>"   file Claude made in a chat sandbox (/mnt/user-data/outputs/...)
 *   "api:<path>"      claude.ai path, sent with the session key (uploads, previews)
 *   "url:<address>"   any web address (session key only for claude.ai)
 *   "inline:<name>"   content already in the app (artifacts, written files)
 */
class Downloads : public QObject
{
    Q_OBJECT
public:
    Downloads(Account *account, QObject *parent = nullptr);

    // chatId: the open chat (for "wiggle:"). content: for "inline:".
    Q_INVOKABLE void fetch(const QString &source, const QString &name,
                           const QString &content = QString(), const QString &chatId = QString());

signals:
    // A download started (running), finished (localFile) or failed (error).
    void changed(const QString &source, const QString &localFile, const QString &error, bool running);

private:
    void save(const QString &source, const QString &name, const QByteArray &data);

    Account *m_account;
};

#endif
