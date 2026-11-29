#include "notifier.h"

#include <QDateTime>
#include <QHash>
#include <QVariantList>
#include <nemonotifications-qt5/notification.h>

void Notifier::notify(const QString &summary, const QString &body, const QString &method, const QString &id)
{
    static QHash<QString, uint> shown;   // id -> notification id (replace, not pile up)

    QString text = body.simplified();
    if (text.length() > 200)
        text = text.left(199) + QChar(0x2026);

    Notification n;
    n.setAppName(tr("Claude Chat"));
    n.setAppIcon(QStringLiteral("harbour-claudechat"));
    n.setCategory(QStringLiteral("x-nemo.messaging.im"));
    n.setSummary(summary);
    n.setBody(text);
    n.setPreviewSummary(summary);
    n.setPreviewBody(text);
    n.setTimestamp(QDateTime::currentDateTime());
    if (shown.contains(id))
        n.setReplacesId(shown.value(id));
    n.setRemoteActions(QVariantList() << Notification::remoteAction(
        QStringLiteral("default"), QString(),
        QStringLiteral("org.roterfux.harbour-claudechat"),
        QStringLiteral("/org/roterfux/claudechat"),
        QStringLiteral("org.roterfux.claudechat"),
        method, QVariantList() << id));
    n.publish();
    shown.insert(id, n.replacesId());
}
