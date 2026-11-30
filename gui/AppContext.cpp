#include "gui/AppContext.h"
#include "core/Audit.h"

#include <QDir>

namespace wl {

QString AppContext::configDir() const
{
    return QDir(projectRoot).filePath(QStringLiteral("config"));
}

QString AppContext::logsDir() const
{
    return QDir(projectRoot).filePath(QStringLiteral("logs"));
}

QString AppContext::capturesDir() const
{
    return QDir(projectRoot).filePath(QStringLiteral("captures"));
}

QString AppContext::scopePath() const
{
    return QDir(configDir()).filePath(QStringLiteral("scope.json"));
}

QString AppContext::identityPath() const
{
    return QDir(configDir()).filePath(QStringLiteral("adapters.json"));
}

const Adapter *AppContext::adapterById(const QString &id) const
{
    for (const Adapter &a : adapters) {
        if (a.id == id)
            return &a;
    }
    return nullptr;
}

QString AppContext::ifaceFor(const QString &id) const
{
    const Adapter *a = adapterById(id);
    return a ? a->iface : QString();
}

void AppContext::auditUi(const QString &action, const QString &adapterId,
                         const QString &target, const QString &risk,
                         const QString &result, const QString &note)
{
    if (!uiAudit)
        return;
    AuditRecord r;
    r.actor = QStringLiteral("gui");
    r.action = action;
    r.adapter = adapterId;
    if (const Adapter *a = adapterById(adapterId))
        r.usbPath = a->usbPath;
    r.target = target;
    r.risk = risk;
    r.result = result;
    r.note = note;
    uiAudit->append(r);
}

}
