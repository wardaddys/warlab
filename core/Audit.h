#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace wl {

struct AuditRecord
{
    QDateTime ts = QDateTime::currentDateTime();
    QString actor = QStringLiteral("gui");
    QString adapter;
    QString usbPath;
    QString action;
    QString target;
    QString risk;
    QString result;
    QStringList argv;
    int exit = 0;
    QString stdoutText;
    QString stderrText;
    QString note;

    QJsonObject toJson() const;
    static AuditRecord fromJson(const QJsonObject &o);
    QString toJsonLine() const;
};

class AuditLog
{
public:
    explicit AuditLog(QString path = QString());

    void setPath(const QString &path) { m_path = path; }
    QString path() const { return m_path; }

    bool append(const AuditRecord &r);
    QVector<AuditRecord> tail(int maxLines = 500) const;
    int lineCount() const;

    static QString defaultUiPath(const QString &projectRoot);
    static QString defaultPrivilegedPath();

private:
    QString m_path;
};

}
