#ifndef NOTIFIER_H
#define NOTIFIER_H

#include <QObject>

/*
 * Sailfish notifications. Tapping one opens the chat or session it is about
 * (D-Bus call to AppService). One notification per chat/session: a newer one
 * replaces the older.
 */
class Notifier : public QObject
{
    Q_OBJECT

public:
    explicit Notifier(QObject *parent = nullptr) : QObject(parent) {}

    // method: "openChat" or "openSession"
    Q_INVOKABLE void notify(const QString &summary, const QString &body,
                            const QString &method, const QString &id);
};

#endif
