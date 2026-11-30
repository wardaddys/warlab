#pragma once

#include "core/Adapter.h"

#include <QObject>
#include <QString>
#include <QVector>

namespace wl {

class AdapterRegistry;
class HelperClient;
class AuditLog;
class Scope;
class DeckBridge;

enum class AdapterMode { Auto, WatchAct, Both };

class AppEvents : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;

signals:

    void adaptersChanged();

    void adapterModeChanged(AdapterMode mode);

    void refreshRequested();

    void navigateRequested(const QString &title);

    void panicRequested();

    void armStateChanged(bool armed);
};

struct AppContext
{
    AppEvents *events = nullptr;
    AdapterRegistry *registry = nullptr;
    HelperClient *helper = nullptr;
    AuditLog *uiAudit = nullptr;
    Scope *scope = nullptr;
    DeckBridge *deck = nullptr;

    QVector<Adapter> adapters;
    QString projectRoot;
    AdapterMode adapterMode = AdapterMode::Auto;

    QString configDir() const;
    QString logsDir() const;
    QString capturesDir() const;
    QString scopePath() const;
    QString identityPath() const;

    const Adapter *adapterById(const QString &id) const;
    QString ifaceFor(const QString &id) const;

    void auditUi(const QString &action, const QString &adapterId, const QString &target,
                 const QString &risk, const QString &result, const QString &note = QString());
};

}
