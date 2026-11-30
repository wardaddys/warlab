#include "core/Audit.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

namespace wl {

namespace {

constexpr int kMaxField = 4096;

QString truncate(const QString &s)
{
    if (s.size() <= kMaxField)
        return s;
    return s.left(kMaxField) + QStringLiteral("\n…[truncated]");
}

}

QJsonObject AuditRecord::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("ts")] = ts.toString(Qt::ISODateWithMs);
    o[QStringLiteral("actor")] = actor;
    o[QStringLiteral("adapter")] = adapter;
    o[QStringLiteral("usb_path")] = usbPath;
    o[QStringLiteral("action")] = action;
    o[QStringLiteral("target")] = target;
    o[QStringLiteral("risk")] = risk;
    o[QStringLiteral("result")] = result;
    o[QStringLiteral("argv")] = QJsonArray::fromStringList(argv);
    o[QStringLiteral("exit")] = exit;
    o[QStringLiteral("stdout")] = truncate(stdoutText);
    o[QStringLiteral("stderr")] = truncate(stderrText);
    o[QStringLiteral("note")] = note;
    return o;
}

AuditRecord AuditRecord::fromJson(const QJsonObject &o)
{
    AuditRecord r;
    r.ts = QDateTime::fromString(o.value(QStringLiteral("ts")).toString(), Qt::ISODateWithMs);
    if (!r.ts.isValid())
        r.ts = QDateTime::currentDateTime();
    r.actor = o.value(QStringLiteral("actor")).toString();
    r.adapter = o.value(QStringLiteral("adapter")).toString();
    r.usbPath = o.value(QStringLiteral("usb_path")).toString();
    r.action = o.value(QStringLiteral("action")).toString();
    r.target = o.value(QStringLiteral("target")).toString();
    r.risk = o.value(QStringLiteral("risk")).toString();
    r.result = o.value(QStringLiteral("result")).toString();
    for (const QJsonValue &v : o.value(QStringLiteral("argv")).toArray())
        r.argv.append(v.toString());
    r.exit = o.value(QStringLiteral("exit")).toInt();
    r.stdoutText = o.value(QStringLiteral("stdout")).toString();
    r.stderrText = o.value(QStringLiteral("stderr")).toString();
    r.note = o.value(QStringLiteral("note")).toString();
    return r;
}

QString AuditRecord::toJsonLine() const
{
    return QString::fromUtf8(QJsonDocument(toJson()).toJson(QJsonDocument::Compact));
}

AuditLog::AuditLog(QString path)
    : m_path(std::move(path))
{
}

QString AuditLog::defaultUiPath(const QString &projectRoot)
{
    return QDir(projectRoot).filePath(QStringLiteral("logs/ui-audit.jsonl"));
}

QString AuditLog::defaultPrivilegedPath()
{
    return QStringLiteral("/var/log/warlab/audit.jsonl");
}

bool AuditLog::append(const AuditRecord &r)
{
    if (m_path.isEmpty())
        return false;
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QFile f(m_path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return false;
    f.write(r.toJsonLine().toUtf8());
    f.write("\n");
    f.close();
    return true;
}

QVector<AuditRecord> AuditLog::tail(int maxLines) const
{
    QVector<AuditRecord> out;
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return out;

    const QByteArray all = f.readAll();
    const QList<QByteArray> lines = all.split('\n');
    const int start = qMax(0, lines.size() - maxLines);
    for (int i = start; i < lines.size(); ++i) {
        const QByteArray line = lines.at(i).trimmed();
        if (line.isEmpty())
            continue;
        QJsonParseError pe{};
        const QJsonDocument doc = QJsonDocument::fromJson(line, &pe);
        if (pe.error != QJsonParseError::NoError || !doc.isObject())
            continue;
        out.push_back(AuditRecord::fromJson(doc.object()));
    }
    return out;
}

int AuditLog::lineCount() const
{
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return 0;
    int n = 0;
    while (!f.atEnd()) {
        f.readLine();
        ++n;
    }
    return n;
}

}
