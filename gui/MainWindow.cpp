#include "gui/MainWindow.h"
#include "gui/Shell.h"
#include "gui/Theme.h"
#include "gui/widgets/Controls.h"

#include "core/AdapterRegistry.h"
#include "core/Audit.h"
#include "core/HelperClient.h"
#include "core/Scope.h"
#include "gui/DeckBridge.h"

#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeySequence>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>

#include <functional>
#include <QShortcut>
#include <QLabel>
#include <QPushButton>
#include <QStatusBar>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>

namespace wl {

MainWindow::MainWindow(const QString &projectRoot, QWidget *parent)
    : QMainWindow(parent)
    , m_projectRoot(projectRoot)
{
    m_ctx.projectRoot = projectRoot;

    QDir().mkpath(m_ctx.configDir());
    QDir().mkpath(m_ctx.logsDir());
    QDir().mkpath(m_ctx.capturesDir());

    m_ctx.events = new AppEvents(this);

    m_registry = new AdapterRegistry();

    m_registry->setPersistPath(m_ctx.identityPath());
    m_helper = new HelperClient(this);
    m_uiAudit = new AuditLog(AuditLog::defaultUiPath(projectRoot));
    m_scope = new Scope(Scope::load(m_ctx.scopePath()));
    m_deck = new DeckBridge(this);

    m_ctx.registry = m_registry;
    m_ctx.helper = m_helper;
    m_ctx.uiAudit = m_uiAudit;
    m_ctx.scope = m_scope;
    m_ctx.deck = m_deck;

    setWindowTitle(QStringLiteral("warlab"));
    resize(1180, 760);

    auto *central = new QWidget(this);
    auto *v = new QVBoxLayout(central);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);

    v->addWidget(buildHeader());

    m_shell = new Shell(&m_ctx, central);
    v->addWidget(m_shell, 1);

    v->addWidget(buildConsole());

    setCentralWidget(central);

    m_statusState = new QLabel(QStringLiteral("● Ready"), this);
    m_statusState->setStyleSheet(QStringLiteral("color: #30D158;"));
    m_statusLast = new QLabel(QStringLiteral("last: —"), this);
    m_statusLast->setStyleSheet(QStringLiteral("color: #A3AAB5;"));
    m_statusClock = new QLabel(this);
    m_statusClock->setFont(theme::monoFont(12));
    m_statusClock->setStyleSheet(QStringLiteral("color: #6E7681;"));

    statusBar()->addWidget(m_statusState);
    statusBar()->addWidget(m_statusLast, 1);
    statusBar()->addPermanentWidget(m_statusClock);
    statusBar()->setSizeGripEnabled(false);

    connect(m_shell, &Shell::pageChanged, this, [this](const QString &title) {
        m_statusLast->setText(QStringLiteral("view: %1").arg(title));
    });

    m_clock = new QTimer(this);
    m_clock->setInterval(1000);
    connect(m_clock, &QTimer::timeout, this, &MainWindow::tickClock);
    m_clock->start();
    tickClock();

    connect(m_ctx.events, &AppEvents::refreshRequested, this, &MainWindow::refreshAdapters);
    auto *refreshKey = new QShortcut(QKeySequence(QStringLiteral("Ctrl+R")), this);
    connect(refreshKey, &QShortcut::activated, this, &MainWindow::refreshAdapters);

    for (int i = 0; i < m_shell->count() && i < 9; ++i) {
        auto *key = new QShortcut(QKeySequence(QStringLiteral("Ctrl+%1").arg(i + 1)), this);
        connect(key, &QShortcut::activated, this, [this, i] { m_shell->selectIndex(i); });
    }

    auto *paletteKey = new QShortcut(QKeySequence(QStringLiteral("Ctrl+K")), this);
    connect(paletteKey, &QShortcut::activated, this, &MainWindow::openPalette);

    refreshAdapters();
    auto *rescan = new QTimer(this);
    rescan->setInterval(5000);
    connect(rescan, &QTimer::timeout, this, &MainWindow::refreshAdapters);
    rescan->start();

    m_ppsTimer = new QTimer(this);
    m_ppsTimer->setInterval(1000);
    connect(m_ppsTimer, &QTimer::timeout, this, &MainWindow::samplePps);
    m_ppsTimer->start();

    m_deck->start();
}

MainWindow::~MainWindow()
{
    delete m_scope;
    delete m_uiAudit;
    delete m_registry;
}

QWidget *MainWindow::buildHeader()
{
    auto *header = new QWidget(this);
    header->setFixedHeight(64);
    header->setStyleSheet(QStringLiteral("background: #101216;"));

    auto *h = new QHBoxLayout(header);
    h->setContentsMargins(18, 0, 18, 0);
    h->setSpacing(10);

    auto *brand = new QLabel(QStringLiteral("◈  warlab"), header);
    brand->setFont(theme::uiFont(17, QFont::DemiBold, true));
    brand->setStyleSheet(QStringLiteral("color: #F5F6F8;"));
    h->addWidget(brand);
    h->addSpacing(14);

    m_pillA = new Pill(header);
    m_pillA->setTitle(QStringLiteral("A"));
    m_pillA->setSubtitle(QStringLiteral("—"));
    m_pillB = new Pill(header);
    m_pillB->setTitle(QStringLiteral("B"));
    m_pillB->setSubtitle(QStringLiteral("—"));
    h->addWidget(m_pillA);
    h->addWidget(m_pillB);

    m_armBadge = new QLabel(QStringLiteral("● ARMED"), header);
    m_armBadge->setFont(theme::uiFont(12, QFont::DemiBold));
    m_armBadge->setStyleSheet(QStringLiteral("color:#F5A524; padding:0 10px;"));
    m_armBadge->setVisible(false);
    h->addWidget(m_armBadge);
    connect(m_ctx.events, &AppEvents::armStateChanged, this,
            [this](bool armed) { m_armBadge->setVisible(armed); });

    m_deckBadge = new QLabel(header);
    m_deckBadge->setFont(theme::uiFont(12, QFont::DemiBold));
    m_deckBadge->setToolTip(QStringLiteral("USB-CDC telemetry link to the deck"));
    h->addWidget(m_deckBadge);
    auto reflectDeck = [this](bool up) {
        m_deckBadge->setText(up ? QStringLiteral("◈ deck") : QStringLiteral("◈ no deck"));
        m_deckBadge->setStyleSheet(up ? QStringLiteral("color:#34D399; padding:0 10px;")
                                      : QStringLiteral("color:#6E7681; padding:0 10px;"));
    };
    connect(m_deck, &DeckBridge::linkChanged, this, reflectDeck);
    reflectDeck(m_deck->connected());

    h->addStretch(1);

    auto *adapterMode = new QComboBox(header);
    adapterMode->addItem(QStringLiteral("Adapters: Auto"), static_cast<int>(AdapterMode::Auto));
    adapterMode->addItem(QStringLiteral("One watches, one acts"), static_cast<int>(AdapterMode::WatchAct));
    adapterMode->addItem(QStringLiteral("Both together"), static_cast<int>(AdapterMode::Both));
    adapterMode->setToolTip(QStringLiteral("How your two WiFi sticks share the work"));
    connect(adapterMode, &QComboBox::currentIndexChanged, this, [this, adapterMode](int) {
        m_ctx.adapterMode = static_cast<AdapterMode>(adapterMode->currentData().toInt());
        emit m_ctx.events->adapterModeChanged(m_ctx.adapterMode);
    });
    h->addWidget(adapterMode);

    m_unlockBtn = new QPushButton(header);
    m_unlockBtn->setCursor(Qt::PointingHandCursor);
    m_unlockBtn->setToolTip(QStringLiteral("Authenticate once so later actions run without re-prompting"));
    connect(m_unlockBtn, &QPushButton::clicked, this, [this] { m_helper->unlock(); });
    h->addWidget(m_unlockBtn);

    auto reflectLock = [this](bool unlocked) {
        m_unlockBtn->setText(unlocked ? QStringLiteral("🔓  Root ready")
                                      : QStringLiteral("🔒  Unlock root"));
        m_unlockBtn->setEnabled(!unlocked);
        m_unlockBtn->setStyleSheet(unlocked ? QStringLiteral("color:#30D158;")
                                            : QStringLiteral("color:#F5F6F8;"));
    };
    connect(m_helper, &HelperClient::lockStateChanged, this, reflectLock);
    reflectLock(m_helper->unlocked());

    auto *panic = new QPushButton(QStringLiteral("■  STOP"), header);
    panic->setCursor(Qt::PointingHandCursor);
    panic->setToolTip(QStringLiteral("Emergency stop: halts any running action, lowers both adapters, and disarms."));
    const QString panicCalm = QStringLiteral(
        "QPushButton{background:transparent;border:1px solid rgba(255,59,82,0.45);"
        "color:#FF8A98;border-radius:8px;padding:6px 14px;font-weight:600;}"
        "QPushButton:hover{background:rgba(255,59,82,0.14);}");
    const QString panicHot = QStringLiteral(
        "QPushButton{background:#FF3B52;border:1px solid #FF3B52;color:#FFFFFF;"
        "border-radius:8px;padding:6px 14px;font-weight:700;}"
        "QPushButton:hover{background:#FF5569;}");
    panic->setStyleSheet(panicCalm);
    connect(panic, &QPushButton::clicked, this, &MainWindow::onPanic);
    connect(m_ctx.events, &AppEvents::armStateChanged, this,
            [panic, panicCalm, panicHot](bool armed) { panic->setStyleSheet(armed ? panicHot : panicCalm); });
    h->addWidget(panic);

    return header;
}

QWidget *MainWindow::buildConsole()
{
    auto *wrap = new QWidget(this);
    auto *v = new QVBoxLayout(wrap);
    v->setContentsMargins(14, 4, 14, 10);
    v->setSpacing(4);

    auto *label = new QLabel(QStringLiteral("ROOT CONSOLE"), wrap);
    label->setProperty("role", "label");
    v->addWidget(label);

    m_console = new QPlainTextEdit(wrap);
    m_console->setReadOnly(true);
    m_console->setMaximumHeight(96);
    m_console->setFont(theme::monoFont(12));
    m_console->setStyleSheet(QStringLiteral(
        "background:#0D0F13; border:1px solid rgba(255,255,255,0.06); border-radius:10px;"));
    m_console->setPlaceholderText(
        QStringLiteral("Privileged commands run through pkexec appear here."));
    v->addWidget(m_console);

    connect(m_helper, &HelperClient::finished, this,
            [this](const QString &action, const QJsonObject &reply) {
                QStringList argv;
                for (const QJsonValue &a : reply.value(QStringLiteral("argv")).toArray())
                    argv << a.toString();
                const QString cmd = argv.isEmpty() ? action : argv.join(QLatin1Char(' '));
                m_console->appendPlainText(QStringLiteral("root$ %1").arg(cmd));
                if (reply.value(QStringLiteral("ok")).toBool()) {
                    m_console->appendPlainText(QStringLiteral("  ok"));
                } else {
                    const QString err = reply.value(QStringLiteral("error")).toString();
                    m_console->appendPlainText(
                        QStringLiteral("  %1").arg(err.isEmpty() ? QStringLiteral("failed") : err));
                }
            });

    return wrap;
}

void MainWindow::openPalette()
{
    struct Cmd { QString label; std::function<void()> run; };
    QVector<Cmd> cmds;
    const QStringList titles = m_shell->titles();
    for (int i = 0; i < titles.size(); ++i)
        cmds.push_back({QStringLiteral("Go to %1").arg(titles[i]), [this, i] { m_shell->selectIndex(i); }});
    cmds.push_back({QStringLiteral("Unlock root"), [this] { m_helper->unlock(); }});
    cmds.push_back({QStringLiteral("Refresh adapters"), [this] { refreshAdapters(); }});
    cmds.push_back({QStringLiteral("Panic and stop"), [this] { onPanic(); }});

    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Command palette"));
    dlg.setModal(true);
    dlg.resize(460, 340);
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(12, 12, 12, 12);
    v->setSpacing(8);

    auto *search = new QLineEdit(&dlg);
    search->setPlaceholderText(QStringLiteral("Type a command…"));
    v->addWidget(search);
    auto *list = new QListWidget(&dlg);
    v->addWidget(list, 1);

    auto rebuild = [&](const QString &q) {
        list->clear();
        for (const Cmd &c : cmds) {
            if (q.isEmpty() || c.label.contains(q, Qt::CaseInsensitive))
                list->addItem(c.label);
        }
        if (list->count() > 0)
            list->setCurrentRow(0);
    };
    rebuild(QString());

    auto runCurrent = [&] {
        const QListWidgetItem *it = list->currentItem();
        if (!it)
            return;
        const QString label = it->text();
        for (const Cmd &c : cmds) {
            if (c.label == label) {
                dlg.accept();
                c.run();
                return;
            }
        }
    };

    connect(search, &QLineEdit::textChanged, &dlg, [&](const QString &q) { rebuild(q); });
    connect(search, &QLineEdit::returnPressed, &dlg, [&] { runCurrent(); });
    connect(list, &QListWidget::itemActivated, &dlg, [&] { runCurrent(); });
    connect(list, &QListWidget::itemDoubleClicked, &dlg, [&] { runCurrent(); });

    search->setFocus();
    dlg.exec();
}

void MainWindow::tickClock()
{
    m_statusClock->setText(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")));
}

static QColor colourForMode(const QString &state)
{
    if (state == QLatin1String("monitor")) return theme::info();
    if (state == QLatin1String("managed")) return theme::success();
    if (state == QLatin1String("AP"))      return theme::accent();
    if (state == QLatin1String("down"))    return theme::warning();
    return theme::idle();
}

void MainWindow::updatePills()
{
    auto apply = [this](Pill *pill, const Adapter *a) {
        if (!a) {
            pill->setSubtitle(QStringLiteral("absent"));
            pill->setDotColour(theme::idle());
            return;
        }
        QString s = a->stateLabel();
        if (a->channel > 0)
            s += QStringLiteral(" · ch %1").arg(a->channel);
        if (a->txPowerDbm > 0.0)
            s += QStringLiteral(" · %1 dBm").arg(a->txPowerDbm, 0, 'f', 0);
        const double pps = m_ppsById.value(a->id, -1.0);
        if (a->up && pps >= 0.0)
            s += pps >= 1000.0 ? QStringLiteral(" · %1k pps").arg(pps / 1000.0, 0, 'f', 1)
                               : QStringLiteral(" · %1 pps").arg(pps, 0, 'f', 0);
        pill->setSubtitle(s);
        pill->setDotColour(colourForMode(a->stateLabel()));
    };
    apply(m_pillA, m_ctx.adapterById(QStringLiteral("A")));
    apply(m_pillB, m_ctx.adapterById(QStringLiteral("B")));
}

static quint64 readCounter(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return 0;
    return f.readAll().trimmed().toULongLong();
}

void MainWindow::samplePps()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (const Adapter &a : m_ctx.adapters) {
        if (!a.present || a.iface.isEmpty())
            continue;
        const QString base = QStringLiteral("/sys/class/net/%1/statistics/").arg(a.iface);
        const quint64 pkts = readCounter(base + QStringLiteral("rx_packets"))
                             + readCounter(base + QStringLiteral("tx_packets"));
        if (m_pktLast.contains(a.iface)) {
            const qint64 dtMs = now - m_pktLastMs.value(a.iface);
            const quint64 last = m_pktLast.value(a.iface);
            if (dtMs > 0 && pkts >= last)
                m_ppsById[a.id] = static_cast<double>(pkts - last) * 1000.0 / static_cast<double>(dtMs);
        }
        m_pktLast[a.iface] = pkts;
        m_pktLastMs[a.iface] = now;
    }
    updatePills();
}

void MainWindow::refreshAdapters()
{
    m_ctx.adapters = m_registry->scan();
    updatePills();
    emit m_ctx.events->adaptersChanged();
}

void MainWindow::onPanic()
{
    m_helper->stop();

    emit m_ctx.events->panicRequested();

    for (const Adapter &a : m_ctx.adapters) {
        if (!a.present || a.usbPath.isEmpty())
            continue;
        QJsonObject p;
        p[QStringLiteral("usb_path")] = a.usbPath;
        p[QStringLiteral("up")] = false;
        m_helper->call(QStringLiteral("radio.set_link"), p);
    }

    m_ctx.auditUi(QStringLiteral("panic"), QString(), QString(),
                  QStringLiteral("C"), QStringLiteral("ok"),
                  QStringLiteral("operator pressed STOP"));
    m_statusState->setText(QStringLiteral("● Stopped"));
    m_statusState->setStyleSheet(QStringLiteral("color: #FF9F0A;"));
    QTimer::singleShot(1500, this, [this] {
        m_statusState->setText(QStringLiteral("● Ready"));
        m_statusState->setStyleSheet(QStringLiteral("color: #30D158;"));
    });
}

}
