#ifndef LISTMODEL_H
#define LISTMODEL_H

#include <QAbstractListModel>
#include <QStringList>
#include <QVariantMap>

/*
 * List model over plain maps, for QML ListViews. setItems() changes only
 * what differs, so delegates of unchanged rows stay (no flicker, no
 * re-rendered Markdown, scroll position kept):
 *  - with a key ("uuid", "id"): rows are matched by key, moved, inserted,
 *    removed (chat and session lists),
 *  - without a key: rows are matched by position (message lists, which
 *    mostly grow at the end).
 */
class ListModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)

public:
    ListModel(const QStringList &roles, const QString &key, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_items.size(); }
    void setItems(const QVariantList &items);
    QVariantList items() const;

    Q_INVOKABLE QVariantMap get(int row) const;

signals:
    void countChanged();

private:
    void updateRow(int row, const QVariantMap &item);

    QStringList m_roles;
    QString m_key;
    QList<QVariantMap> m_items;
};

#endif
