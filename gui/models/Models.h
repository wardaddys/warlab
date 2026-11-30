#pragma once

#include "core/Audit.h"
#include "core/Iw.h"
#include "core/Scope.h"

#include <QAbstractTableModel>
#include <QVector>

namespace wl {

class ApModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit ApModel(QObject *parent = nullptr);

    void setResults(const QVector<ScanResult> &results);
    const ScanResult &at(int row) const { return m_rows.at(row); }

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;

private:
    QVector<ScanResult> m_rows;
};

class ClientModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit ClientModel(QObject *parent = nullptr);

    void setStations(const QVector<StationInfo> &stations);

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;

private:
    QVector<StationInfo> m_rows;
};

class LogModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit LogModel(QObject *parent = nullptr);

    void setRecords(const QVector<AuditRecord> &records);
    void prepend(const AuditRecord &record);

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;

private:
    QVector<AuditRecord> m_rows;
};

class ScopeModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit ScopeModel(QObject *parent = nullptr);

    void setEntries(const QVector<ScopeEntry> &entries);
    QVector<ScopeEntry> entries() const { return m_rows; }

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;

private:
    QVector<ScopeEntry> m_rows;
};

}
