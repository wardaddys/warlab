#pragma once

#include <QString>
#include <QVector>

namespace wl {

struct ScopeEntry
{
    QString label;
    QString bssid;
    QString notes;
};

class Scope
{
public:
    QVector<ScopeEntry> entries;

    static Scope load(const QString &path, QString *error = nullptr);
    bool save(const QString &path, QString *error = nullptr) const;

    bool contains(const QString &bssid) const;
    bool isEmpty() const { return entries.isEmpty(); }

    void add(const ScopeEntry &e);
    bool removeBssid(const QString &bssid);

    static bool validBssid(const QString &bssid);
    static QString normaliseBssid(const QString &bssid);
};

}
