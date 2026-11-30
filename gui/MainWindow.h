#pragma once

#include "gui/AppContext.h"

#include <QMainWindow>

class QLabel;
class QTimer;
class QPushButton;

namespace wl {

class AdapterRegistry;
class HelperClient;
class AuditLog;
class Scope;
class Shell;
class Pill;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(const QString &projectRoot, QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void refreshAdapters();
    void onPanic();

private:
    QWidget *buildHeader();
    void tickClock();

    QString m_projectRoot;
    AppContext m_ctx;

    AdapterRegistry *m_registry = nullptr;
    HelperClient *m_helper = nullptr;
    AuditLog *m_uiAudit = nullptr;
    Scope *m_scope = nullptr;

    Shell *m_shell = nullptr;
    Pill *m_pillA = nullptr;
    Pill *m_pillB = nullptr;
    QLabel *m_armBadge = nullptr;
    QPushButton *m_unlockBtn = nullptr;
    QLabel *m_statusState = nullptr;
    QLabel *m_statusLast = nullptr;
    QLabel *m_statusClock = nullptr;
    QTimer *m_clock = nullptr;
};

}
