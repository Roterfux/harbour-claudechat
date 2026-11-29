#ifndef APPSERVICE_H
#define APPSERVICE_H

#include <QObject>

/*
 * D-Bus entry point: org.roterfux.harbour-claudechat, /org/roterfux/claudechat,
 * interface org.roterfux.claudechat. Notification taps call it (and start
 * the app through D-Bus activation when it is not running).
 */
class AppService : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.roterfux.claudechat")

public:
    explicit AppService(QObject *parent = nullptr) : QObject(parent) {}
    bool registerOnBus();

public slots:
    Q_SCRIPTABLE void openChat(const QString &uuid) { emit openChatRequested(uuid); }
    Q_SCRIPTABLE void openSession(const QString &sessionUuid) { emit openSessionRequested(sessionUuid); }
    Q_SCRIPTABLE void activate() { emit activateRequested(); }

signals:
    void openChatRequested(const QString &uuid);
    void openSessionRequested(const QString &sessionUuid);
    void activateRequested();
};

#endif
