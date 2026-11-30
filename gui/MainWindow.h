#pragma once

#include "gui/AppContext.h"

#include <QHash>
#include <QMainWindow>
#include <QString>

class QLabel;
class QTimer;
class QPushButton;
class QPlainTextEdit;

namespace wl {

class AdapterRegistry;
class HelperClient;
class AuditLog;
class Scope;
class Shell;
class Pill;
class DeckBridge;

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
    QWidget *buildConsole();
    void openPalette();
    void tickClock();
    void updatePills();
    void samplePps();

    QString m_projectRoot;
    AppContext m_ctx;

    AdapterRegistry *m_registry = nullptr;
    HelperClient *m_helper = nullptr;
    AuditLog *m_uiAudit = nullptr;
    Scope *m_scope = nullptr;
    DeckBridge *m_deck = nullptr;

    Shell *m_shell = nullptr;
    Pill *m_pillA = nullptr;
    Pill *m_pillB = nullptr;
    QLabel *m_armBadge = nullptr;
    QLabel *m_deckBadge = nullptr;
    QPushButton *m_unlockBtn = nullptr;
    QPlainTextEdit *m_console = nullptr;
    QLabel *m_statusState = nullptr;
    QLabel *m_statusLast = nullptr;
    QLabel *m_statusClock = nullptr;
    QTimer *m_clock = nullptr;
    QTimer *m_ppsTimer = nullptr;

    QHash<QString, quint64> m_pktLast;
    QHash<QString, qint64> m_pktLastMs;
    QHash<QString, double> m_ppsById;
};

}
