#include "listmodel.h"

ListModel::ListModel(const QStringList &roles, const QString &key, QObject *parent)
    : QAbstractListModel(parent), m_roles(roles), m_key(key)
{
}

int ListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant ListModel::data(const QModelIndex &index, int role) const
{
    const int i = role - Qt::UserRole;
    if (!index.isValid() || index.row() >= m_items.size() || i < 0 || i >= m_roles.size())
        return QVariant();
    return m_items.at(index.row()).value(m_roles.at(i));
}

QHash<int, QByteArray> ListModel::roleNames() const
{
    QHash<int, QByteArray> names;
    for (int i = 0; i < m_roles.size(); ++i)
        names.insert(Qt::UserRole + i, m_roles.at(i).toUtf8());
    return names;
}

QVariantList ListModel::items() const
{
    QVariantList list;
    for (const QVariantMap &m : m_items)
        list << m;
    return list;
}

QVariantMap ListModel::get(int row) const
{
    return row >= 0 && row < m_items.size() ? m_items.at(row) : QVariantMap();
}

void ListModel::updateRow(int row, const QVariantMap &item)
{
    const QVariantMap &old = m_items.at(row);
    if (old == item)
        return;
    QVector<int> changed;
    for (int i = 0; i < m_roles.size(); ++i)
        if (old.value(m_roles.at(i)) != item.value(m_roles.at(i)))
            changed << Qt::UserRole + i;
    m_items[row] = item;
    if (!changed.isEmpty())
        emit dataChanged(index(row), index(row), changed);
}

void ListModel::setItems(const QVariantList &items)
{
    const int before = m_items.size();

    if (m_key.isEmpty()) {
        const int common = qMin(before, items.size());
        for (int i = 0; i < common; ++i)
            updateRow(i, items.at(i).toMap());
        if (items.size() > before) {
            beginInsertRows(QModelIndex(), before, items.size() - 1);
            for (int i = before; i < items.size(); ++i)
                m_items << items.at(i).toMap();
            endInsertRows();
        }
    } else {
        for (int i = 0; i < items.size(); ++i) {
            const QVariantMap item = items.at(i).toMap();
            const QVariant id = item.value(m_key);
            int found = -1;
            for (int k = i; k < m_items.size(); ++k) {
                if (m_items.at(k).value(m_key) == id) {
                    found = k;
                    break;
                }
            }
            if (found < 0) {
                beginInsertRows(QModelIndex(), i, i);
                m_items.insert(i, item);
                endInsertRows();
                continue;
            }
            if (found != i) {
                beginMoveRows(QModelIndex(), found, found, QModelIndex(), i);
                m_items.move(found, i);
                endMoveRows();
            }
            updateRow(i, item);
        }
    }

    if (m_items.size() > items.size()) {
        beginRemoveRows(QModelIndex(), items.size(), m_items.size() - 1);
        while (m_items.size() > items.size())
            m_items.removeLast();
        endRemoveRows();
    }
    if (m_items.size() != before)
        emit countChanged();
}
