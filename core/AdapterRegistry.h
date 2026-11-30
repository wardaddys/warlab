#pragma once

#include "core/Adapter.h"

#include <QHash>
#include <QVector>

namespace wl {

struct KnownAdapter
{
    QString id;
    QString permMac;
    QString usbPath;
};

class AdapterRegistry
{
public:
    QVector<Adapter> scan();

    bool assignIds(QVector<Adapter> &adapters);

    QVector<KnownAdapter> known() const;
    const KnownAdapter *knownById(const QString &id) const;

    bool setPersistPath(const QString &path);

    bool load(const QString &path);
    bool save(const QString &path) const;

    void refreshLinkState(QVector<Adapter> &adapters) const;

private:
    QHash<QString, KnownAdapter> m_known;
    QString m_persistPath;
};

}
