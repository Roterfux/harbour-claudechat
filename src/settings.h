#ifndef SETTINGS_H
#define SETTINGS_H

#include <QHash>
#include <QObject>
#include <QVariantList>

/*
 * Everything stored on the phone besides the cache:
 * ~/.config/org.roterfux/harbour-claudechat/settings.conf (mode 600).
 * sessionKey, text size, notification switches and the "seen" markers
 * (id -> last change time the user has seen) behind the new/done dots.
 */
class Settings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(qreal textScale READ textScale WRITE setTextScale NOTIFY textScaleChanged)
    Q_PROPERTY(bool notifyChats READ notifyChats WRITE setNotifyChats NOTIFY notifyChanged)
    Q_PROPERTY(bool notifyCode READ notifyCode WRITE setNotifyCode NOTIFY notifyChanged)
    // Thinking, tool calls, tool results, technical notes in message lists
    // (off: only text, files, plans and to-dos).
    Q_PROPERTY(bool showDetails READ showDetails WRITE setShowDetails NOTIFY showDetailsChanged)
    Q_PROPERTY(int startTab READ startTab WRITE setStartTab NOTIFY startTabChanged)

public:
    explicit Settings(QObject *parent = nullptr);

    QString sessionKey() const { return m_sessionKey; }
    void setSessionKey(const QString &key);

    qreal textScale() const { return m_textScale; }
    void setTextScale(qreal scale);
    bool notifyChats() const { return m_notifyChats; }
    void setNotifyChats(bool on);
    bool notifyCode() const { return m_notifyCode; }
    void setNotifyCode(bool on);
    bool showDetails() const { return m_showDetails; }
    void setShowDetails(bool on);
    int startTab() const { return m_startTab; }
    void setStartTab(int tab);

    // Markers. The very first list of a kind counts as seen; items that
    // turn up later (or change later) are unseen until opened.
    void remember(const QVariantList &items, const QString &idKey);
    bool isUnseen(const QString &id, const QString &updatedAt) const;
    void markSeen(const QString &id, const QString &updatedAt);

    // Log out: key, markers and first-list flags go.
    void forgetAccount();

signals:
    void textScaleChanged();
    void notifyChanged();
    void showDetailsChanged();
    void startTabChanged();
    void seenChanged();

private:
    void save(const QString &key, const QVariant &value);
    void saveSeen();

    QString m_sessionKey;
    qreal m_textScale = 0.85;
    bool m_notifyChats = true;
    bool m_notifyCode = true;
    bool m_showDetails = false;
    int m_startTab = 0;
    QHash<QString, QString> m_seen;
};

#endif
