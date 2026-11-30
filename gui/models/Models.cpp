#include "gui/models/Models.h"

#include <QColor>

namespace wl {

ApModel::ApModel(QObject *parent) : QAbstractTableModel(parent) {}

void ApModel::setResults(const QVector<ScanResult> &results)
{
    beginResetModel();
    m_rows = results;
    endResetModel();
}

int ApModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int ApModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 5;
}

QVariant ApModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const ScanResult &r = m_rows.at(index.row());
    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case 0: return r.ssid.isEmpty() ? QStringLiteral("<hidden>") : r.ssid;
        case 1: return r.bssid;
        case 2: return r.channel;
        case 3: return QStringLiteral("%1 dBm").arg(r.signalDbm);
        case 4: return r.security;
        }
    }
    return {};
}

QVariant ApModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (role != Qt::DisplayRole || o != Qt::Horizontal)
        return {};
    static const char *h[] = {"SSID", "BSSID", "Ch", "Signal", "Security"};
    return (section >= 0 && section < 5) ? QString::fromLatin1(h[section]) : QVariant{};
}

ClientModel::ClientModel(QObject *parent) : QAbstractTableModel(parent) {}

void ClientModel::setStations(const QVector<StationInfo> &stations)
{
    beginResetModel();
    m_rows = stations;
    endResetModel();
}

int ClientModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int ClientModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 4;
}

QVariant ClientModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const StationInfo &s = m_rows.at(index.row());
    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case 0: return s.mac;
        case 1: return QStringLiteral("%1 dBm").arg(s.signalDbm);
        case 2: return QString::number(s.rxPackets);
        case 3: return QString::number(s.txPackets);
        }
    }
    return {};
}

QVariant ClientModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (role != Qt::DisplayRole || o != Qt::Horizontal)
        return {};
    static const char *h[] = {"Station", "Signal", "Rx", "Tx"};
    return (section >= 0 && section < 4) ? QString::fromLatin1(h[section]) : QVariant{};
}

LogModel::LogModel(QObject *parent) : QAbstractTableModel(parent) {}

void LogModel::setRecords(const QVector<AuditRecord> &records)
{
    beginResetModel();
    m_rows = records;
    std::reverse(m_rows.begin(), m_rows.end());
    endResetModel();
}

void LogModel::prepend(const AuditRecord &record)
{
    beginInsertRows({}, 0, 0);
    m_rows.prepend(record);
    endInsertRows();
}

int LogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int LogModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 5;
}

QVariant LogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const AuditRecord &r = m_rows.at(index.row());
    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case 0: return r.ts.toString(QStringLiteral("HH:mm:ss"));
        case 1: return r.actor;
        case 2: return r.action;
        case 3: return r.risk;
        case 4: return r.result;
        }
    } else if (role == Qt::ForegroundRole && index.column() == 4) {
        if (r.result == QLatin1String("ok"))
            return QColor(0x30, 0xD1, 0x58);
        return QColor(0xFF, 0x45, 0x3A);
    }
    return {};
}

QVariant LogModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (role != Qt::DisplayRole || o != Qt::Horizontal)
        return {};
    static const char *h[] = {"Time", "Actor", "Action", "Risk", "Result"};
    return (section >= 0 && section < 5) ? QString::fromLatin1(h[section]) : QVariant{};
}

ScopeModel::ScopeModel(QObject *parent) : QAbstractTableModel(parent) {}

void ScopeModel::setEntries(const QVector<ScopeEntry> &entries)
{
    beginResetModel();
    m_rows = entries;
    endResetModel();
}

int ScopeModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

int ScopeModel::columnCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : 3;
}

QVariant ScopeModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_rows.size())
        return {};
    const ScopeEntry &e = m_rows.at(index.row());
    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case 0: return e.label;
        case 1: return e.bssid;
        case 2: return e.notes;
        }
    }
    return {};
}

QVariant ScopeModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (role != Qt::DisplayRole || o != Qt::Horizontal)
        return {};
    static const char *h[] = {"Label", "BSSID", "Notes"};
    return (section >= 0 && section < 3) ? QString::fromLatin1(h[section]) : QVariant{};
}

}
