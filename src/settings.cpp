#include "settings.h"

#include <QDir>
#include <QFile>
#include <QSettings>
#include <QStandardPaths>

namespace {

QString settingsPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + QStringLiteral("/settings.conf");
}

} // namespace

Settings::Settings(QObject *parent)
    : QObject(parent)
{
    QSettings s(settingsPath(), QSettings::IniFormat);
    m_sessionKey = s.value(QStringLiteral("sessionKey")).toString();
    m_textScale = qBound<qreal>(0.6, s.value(QStringLiteral("textScale"), 0.85).toReal(), 1.4);
    m_notifyChats = s.value(QStringLiteral("notifyChats"), true).toBool();
    m_notifyCode = s.value(QStringLiteral("notifyCode"), true).toBool();
    m_showDetails = s.value(QStringLiteral("showDetails"), false).toBool();
    m_startTab = s.value(QStringLiteral("startTab"), 0).toInt();
    s.beginGroup(QStringLiteral("seen"));
    for (const QString &k : s.childKeys())
        m_seen.insert(k, s.value(k).toString());
    s.endGroup();
}

void Settings::save(const QString &key, const QVariant &value)
{
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation));
    {
        QSettings s(settingsPath(), QSettings::IniFormat);
        if (value.isNull())
            s.remove(key);
        else
            s.setValue(key, value);
        s.sync();
    }
    // The key is a password: owner only.
    QFile::setPermissions(settingsPath(), QFileDevice::ReadOwner | QFileDevice::WriteOwner);
}

void Settings::setSessionKey(const QString &key)
{
    m_sessionKey = key;
    save(QStringLiteral("sessionKey"), key.isEmpty() ? QVariant() : QVariant(key));
}

void Settings::setTextScale(qreal scale)
{
    scale = qBound<qreal>(0.6, scale, 1.4);
    if (qFuzzyCompare(scale, m_textScale))
        return;
    m_textScale = scale;
    save(QStringLiteral("textScale"), m_textScale);
    emit textScaleChanged();
}

void Settings::setNotifyChats(bool on)
{
    if (on == m_notifyChats)
        return;
    m_notifyChats = on;
    save(QStringLiteral("notifyChats"), on);
    emit notifyChanged();
}

void Settings::setShowDetails(bool on)
{
    if (on == m_showDetails)
        return;
    m_showDetails = on;
    save(QStringLiteral("showDetails"), on);
    emit showDetailsChanged();
}

void Settings::setNotifyCode(bool on)
{
    if (on == m_notifyCode)
        return;
    m_notifyCode = on;
    save(QStringLiteral("notifyCode"), on);
    emit notifyChanged();
}

void Settings::setStartTab(int tab)
{
    if (tab == m_startTab)
        return;
    m_startTab = tab;
    save(QStringLiteral("startTab"), tab);
    emit startTabChanged();
}

void Settings::saveSeen()
{
    QSettings s(settingsPath(), QSettings::IniFormat);
    s.remove(QStringLiteral("seen"));
    s.beginGroup(QStringLiteral("seen"));
    for (auto it = m_seen.constBegin(); it != m_seen.constEnd(); ++it)
        s.setValue(it.key(), it.value());
    s.endGroup();
}

void Settings::remember(const QVariantList &items, const QString &idKey)
{
    if (items.isEmpty())
        return;
    QSettings s(settingsPath(), QSettings::IniFormat);
    const QString flag = QStringLiteral("seenInit/") + idKey;
    const bool known = s.value(flag).toBool();
    bool changed = false;
    for (const QVariant &v : items) {
        const QVariantMap m = v.toMap();
        const QString id = m.value(idKey).toString();
        if (id.isEmpty() || m_seen.contains(id))
            continue;
        m_seen.insert(id, known ? QString() : m.value(QStringLiteral("updatedAt")).toString());
        changed = true;
    }
    if (!known)
        s.setValue(flag, true);
    if (changed) {
        saveSeen();
        emit seenChanged();
    }
}

bool Settings::isUnseen(const QString &id, const QString &updatedAt) const
{
    return m_seen.contains(id) && !updatedAt.isEmpty() && updatedAt > m_seen.value(id);
}

void Settings::markSeen(const QString &id, const QString &updatedAt)
{
    if (id.isEmpty() || (m_seen.contains(id) && m_seen.value(id) >= updatedAt))
        return;
    m_seen.insert(id, updatedAt);
    saveSeen();
    emit seenChanged();
}

void Settings::forgetAccount()
{
    setSessionKey(QString());
    m_seen.clear();
    QSettings s(settingsPath(), QSettings::IniFormat);
    s.remove(QStringLiteral("seen"));
    s.remove(QStringLiteral("seenInit"));
    emit seenChanged();
}
