#include "gui/tabs/Tabs.h"
#include "gui/AppContext.h"
#include "gui/Theme.h"
#include "gui/widgets/Cards.h"
#include "gui/widgets/Charts.h"
#include "gui/widgets/Controls.h"

#include "core/Adapter.h"
#include "core/HelperClient.h"
#include "core/Scope.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QDateTime>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace wl {

namespace {

constexpr int kDisarmSeconds = 600;

const char *const kActionIds[] = {
    "selftest", "deauth", "disassoc", "fakeauth", "arpreplay",
    "beaconflood", "probeflood", "authdos", "eapolflood"};
const char *const kActionLabels[] = {
    "Self-test", "Deauth", "Disassoc", "Fake auth", "ARP replay",
    "Beacon flood", "Probe flood", "Auth DoS", "EAPOL flood"};
constexpr int kActionCount = 9;

QLabel *fieldLabel(const QString &text, QWidget *parent)
{
    auto *l = new QLabel(text.toUpper(), parent);
    l->setFont(theme::uiFont(11, QFont::DemiBold));
    l->setStyleSheet(QStringLiteral("color:#6E7681;"));
    return l;
}

Card *section(const QString &title, QWidget *parent, QVBoxLayout **body)
{
    auto *c = new Card(parent);
    auto *v = new QVBoxLayout(c);
    v->setContentsMargins(16, 14, 16, 16);
    v->setSpacing(10);
    auto *t = new QLabel(title, c);
    t->setFont(theme::uiFont(13, QFont::DemiBold));
    t->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
    v->addWidget(t);
    *body = v;
    return c;
}

QStringList previewArgv(const QString &action, const QString &iface, const QString &target,
                        const QString &client, int count, int reason, const QString &ssid,
                        const QString &src)
{
    const QString tgt = target.isEmpty() ? QStringLiteral("<target>") : target;
    const QString ifc = iface.isEmpty() ? QStringLiteral("<iface>") : iface;
    if (action == QLatin1String("selftest"))
        return {QStringLiteral("aireplay-ng"), QStringLiteral("--test"), ifc};
    if (action == QLatin1String("deauth")) {
        QStringList a{QStringLiteral("aireplay-ng"), QStringLiteral("--deauth"),
                      QString::number(count), QStringLiteral("-a"), tgt};
        if (Scope::validBssid(client) && client.toLower() != QLatin1String("ff:ff:ff:ff:ff:ff"))
            a << QStringLiteral("-c") << client.toLower();
        a << ifc;
        return a;
    }
    if (action == QLatin1String("disassoc"))
        return {QStringLiteral("aireplay-ng"), QStringLiteral("--deauth"), QString::number(count),
                QStringLiteral("-a"), tgt, QStringLiteral("--reason"), QString::number(reason), ifc};
    if (action == QLatin1String("fakeauth"))
        return {QStringLiteral("aireplay-ng"), QStringLiteral("--fakeauth"), QString::number(count),
                QStringLiteral("-a"), tgt, QStringLiteral("-e"),
                ssid.isEmpty() ? QStringLiteral("<ssid>") : ssid, ifc};
    if (action == QLatin1String("arpreplay"))
        return {QStringLiteral("aireplay-ng"), QStringLiteral("--arpreplay"), QStringLiteral("-b"),
                tgt, QStringLiteral("-h"), src.isEmpty() ? QStringLiteral("<src>") : src, ifc};
    if (action == QLatin1String("beaconflood"))
        return {QStringLiteral("mdk4"), ifc, QStringLiteral("b"), QStringLiteral("-n"),
                ssid.isEmpty() ? QStringLiteral("<ssid>") : ssid, QStringLiteral("-c"),
                QStringLiteral("6")};
    if (action == QLatin1String("probeflood"))
        return {QStringLiteral("mdk4"), ifc, QStringLiteral("p"), QStringLiteral("-t"), tgt};
    if (action == QLatin1String("authdos"))
        return {QStringLiteral("mdk4"), ifc, QStringLiteral("a"), QStringLiteral("-a"), tgt};
    if (action == QLatin1String("eapolflood"))
        return {QStringLiteral("mdk4"), ifc, QStringLiteral("e"), QStringLiteral("-t"), tgt};
    return {};
}

QString nowStamp()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
}

}

InjectTab::InjectTab(AppContext *ctx, QWidget *parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    for (int i = 0; i < kActionCount; ++i)
        m_actionIds << QString::fromLatin1(kActionIds[i]);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 22);
    root->setSpacing(16);

    auto *head = new QHBoxLayout();
    auto *titles = new QVBoxLayout();
    titles->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("Attacks (advanced)"), this);
    title->setFont(theme::uiFont(22, QFont::DemiBold, true));
    title->setStyleSheet(QStringLiteral("color:#F5F6F8;"));
    auto *sub = new QLabel(QStringLiteral("Switch the safety off, pick an action, then Run. This sends real signals — only on your own gear, only in the shielded room, and every run is logged."), this);
    sub->setFont(theme::uiFont(13));
    sub->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
    titles->addWidget(title);
    titles->addWidget(sub);
    head->addLayout(titles);
    head->addStretch(1);
    m_adapterSel = new SegmentedControl(this);
    m_adapterSel->setOptions({QStringLiteral("A"), QStringLiteral("B")});
    head->addWidget(m_adapterSel, 0, Qt::AlignVCenter);
    root->addLayout(head);

    m_hero = new QWidget(this);
    m_hero->setObjectName(QStringLiteral("armHero"));
    m_hero->setAttribute(Qt::WA_StyledBackground, true);
    m_hero->setStyleSheet(QStringLiteral(
        "#armHero { background:#14171C; border:1px solid rgba(255,255,255,0.06); border-radius:20px; }"
        "#armHero[armed=\"true\"] { background: rgba(255,69,58,0.08); border:1px solid #FF453A; }"));
    auto *heroLay = new QHBoxLayout(m_hero);
    heroLay->setContentsMargins(22, 18, 22, 18);
    heroLay->setSpacing(16);

    auto *heroText = new QVBoxLayout();
    heroText->setSpacing(4);
    m_armTitle = new QLabel(QStringLiteral("DISARMED"), m_hero);
    m_armTitle->setFont(theme::uiFont(20, QFont::DemiBold, true));
    m_armTitle->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
    m_armSub = new QLabel(QStringLiteral("Active transmission is blocked."), m_hero);
    m_armSub->setFont(theme::uiFont(13));
    m_armSub->setStyleSheet(QStringLiteral("color:#6E7681;"));
    heroText->addWidget(m_armTitle);
    heroText->addWidget(m_armSub);
    heroLay->addLayout(heroText);
    heroLay->addStretch(1);

    auto *heroRight = new QVBoxLayout();
    heroRight->setSpacing(6);
    m_scopeInfo = new QLabel(QStringLiteral("Scope: 0 targets"), m_hero);
    m_scopeInfo->setFont(theme::uiFont(12, QFont::DemiBold));
    m_scopeInfo->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
    m_scopeInfo->setAlignment(Qt::AlignRight);
    heroRight->addWidget(m_scopeInfo);
    m_armBtn = new QPushButton(QStringLiteral("ARM"), m_hero);
    m_armBtn->setProperty("danger", true);
    m_armBtn->setCursor(Qt::PointingHandCursor);
    m_armBtn->setMinimumWidth(120);
    heroRight->addWidget(m_armBtn, 0, Qt::AlignRight);
    heroLay->addLayout(heroRight);

    m_countdown = new RingGauge(m_hero);
    m_countdown->setDiameter(64);
    m_countdown->setColour(theme::danger());
    m_countdown->setVisible(false);
    heroLay->addWidget(m_countdown, 0, Qt::AlignVCenter);

    root->addWidget(m_hero);

    m_banner = new BannerBar(this);
    root->addWidget(m_banner);

    QVBoxLayout *gridBody = nullptr;
    Card *gridCard = section(QStringLiteral("Action"), this, &gridBody);
    auto *grid = new QGridLayout();
    grid->setSpacing(10);
    auto *group = new QButtonGroup(this);
    group->setExclusive(true);
    const QString cardQss = QStringLiteral(
        "QPushButton { background:#14171C; border:1px solid rgba(255,255,255,0.06);"
        " border-radius:12px; padding:12px 14px; color:#A3AAB5; text-align:left; font-weight:600; }"
        "QPushButton:hover { background:#191D24; }"
        "QPushButton:checked { background: rgba(34,211,238,0.14); border:1px solid #22D3EE; color:#F5F6F8; }");
    for (int i = 0; i < kActionCount; ++i) {
        auto *b = new QPushButton(QString::fromLatin1(kActionLabels[i]), gridCard);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(48);
        b->setStyleSheet(cardQss);
        group->addButton(b, i);
        grid->addWidget(b, i / 4, i % 4);
        m_actionCards << b;
    }
    gridBody->addLayout(grid);
    root->addWidget(gridCard);

    auto *paramRow = new QHBoxLayout();
    paramRow->setSpacing(16);

    QVBoxLayout *paramBody = nullptr;
    Card *paramCard = section(QStringLiteral("Parameters"), this, &paramBody);

    auto makeRow = [&](const QString &label, QWidget *field) -> QWidget * {
        auto *rowW = new QWidget(paramCard);
        auto *hl = new QHBoxLayout(rowW);
        hl->setContentsMargins(0, 0, 0, 0);
        hl->setSpacing(10);
        auto *l = fieldLabel(label, rowW);
        l->setMinimumWidth(64);
        hl->addWidget(l);
        hl->addWidget(field, 1);
        paramBody->addWidget(rowW);
        return rowW;
    };

    m_target = new QComboBox(paramCard);
    m_target->setFont(theme::monoFont(12));
    m_target->setToolTip(QStringLiteral("Only BSSIDs in your scope can be targeted"));
    m_rowTarget = makeRow(QStringLiteral("Target"), m_target);

    m_client = new QComboBox(paramCard);
    m_client->setEditable(true);
    m_client->addItem(QStringLiteral("broadcast"));
    m_client->setFont(theme::monoFont(12));
    m_rowClient = makeRow(QStringLiteral("Client"), m_client);

    m_count = new QSpinBox(paramCard);
    m_count->setRange(1, 1000);
    m_count->setValue(5);
    m_rowCount = makeRow(QStringLiteral("Count"), m_count);

    m_reason = new QComboBox(paramCard);
    for (int r : {1, 2, 3, 4, 5, 7, 8})
        m_reason->addItem(QStringLiteral("%1").arg(r), r);
    m_reason->setCurrentText(QStringLiteral("7"));
    m_rowReason = makeRow(QStringLiteral("Reason"), m_reason);

    m_ssid = new QLineEdit(paramCard);
    m_ssid->setPlaceholderText(QStringLiteral("network name"));
    m_rowSsid = makeRow(QStringLiteral("SSID"), m_ssid);

    m_src = new QLineEdit(paramCard);
    m_src->setFont(theme::monoFont(12));
    m_src->setPlaceholderText(QStringLiteral("source MAC"));
    m_rowSrc = makeRow(QStringLiteral("Source"), m_src);

    paramBody->addStretch(1);
    paramRow->addWidget(paramCard, 1);

    QVBoxLayout *cmdBody = nullptr;
    Card *cmdCard = section(QStringLiteral("Command"), this, &cmdBody);
    m_preview = new CommandPreview(cmdCard);
    cmdBody->addWidget(m_preview);
    m_runBtn = new QPushButton(QStringLiteral("▶ Run"), cmdCard);
    m_runBtn->setProperty("danger", true);
    m_runBtn->setCursor(Qt::PointingHandCursor);
    cmdBody->addWidget(m_runBtn, 0, Qt::AlignLeft);
    cmdBody->addStretch(1);
    paramRow->addWidget(cmdCard, 1);
    root->addLayout(paramRow);

    QVBoxLayout *conBody = nullptr;
    Card *conCard = section(QStringLiteral("Output"), this, &conBody);
    m_console = new Console(conCard);
    conBody->addWidget(m_console);
    root->addWidget(conCard, 1);

    m_disarmTimer = new QTimer(this);
    m_disarmTimer->setInterval(1000);

    connect(group, &QButtonGroup::idClicked, this, &InjectTab::selectAction);
    connect(m_armBtn, &QPushButton::clicked, this, [this] {
        if (m_armed)
            setArmed(false);
        else
            setArmed(true);
    });
    connect(m_runBtn, &QPushButton::clicked, this, &InjectTab::run);
    connect(m_disarmTimer, &QTimer::timeout, this, &InjectTab::tickDisarm);
    connect(m_target, &QComboBox::currentIndexChanged, this, [this] { updatePreview(); });
    connect(m_client, &QComboBox::currentTextChanged, this, [this] { updatePreview(); });
    connect(m_count, &QSpinBox::valueChanged, this, [this] { updatePreview(); });
    connect(m_reason, &QComboBox::currentIndexChanged, this, [this] { updatePreview(); });
    connect(m_ssid, &QLineEdit::textChanged, this, [this] { updatePreview(); });
    connect(m_src, &QLineEdit::textChanged, this, [this] { updatePreview(); });

    if (m_ctx->events) {
        connect(m_ctx->events, &AppEvents::adaptersChanged, this, &InjectTab::onAdaptersChanged);
        connect(m_ctx->events, &AppEvents::panicRequested, this, [this] { setArmed(false); });
    }
    if (m_ctx->helper)
        connect(m_ctx->helper, &HelperClient::finished, this,
                [this](const QString &action, const QJsonObject &reply) {
                    if (action == QLatin1String("inject.run"))
                        onReply(reply);
                });

    m_actionCards.first()->setChecked(true);
    selectAction(0);
    reloadScope();
    onAdaptersChanged();
}

const Adapter *InjectTab::current() const
{
    const int i = m_adapterSel->currentIndex();
    if (i < 0 || i >= m_adapterIds.size())
        return nullptr;
    return m_ctx->adapterById(m_adapterIds.at(i));
}

void InjectTab::onAdaptersChanged()
{
    QStringList ids;
    for (const Adapter &a : m_ctx->adapters) {
        if (a.id != QLatin1String("?"))
            ids << a.id;
    }
    std::sort(ids.begin(), ids.end());
    if (ids != m_adapterIds) {
        const QString was = (m_adapterSel->currentIndex() >= 0 && m_adapterSel->currentIndex() < m_adapterIds.size())
                                ? m_adapterIds.at(m_adapterSel->currentIndex()) : QString();
        m_adapterIds = ids;
        m_adapterSel->setOptions(ids.isEmpty() ? QStringList{QStringLiteral("—")} : ids);
        int sel = ids.indexOf(was);
        m_adapterSel->setCurrentIndex(sel < 0 ? 0 : sel);
    }
    reloadScope();
    updatePreview();
}

void InjectTab::reloadScope()
{
    const QString was = m_target->currentData().toString();
    m_target->blockSignals(true);
    m_target->clear();
    int n = 0;
    if (m_ctx->scope) {
        for (const ScopeEntry &e : m_ctx->scope->entries) {
            const QString lbl = e.label.isEmpty() ? e.bssid : QStringLiteral("%1 — %2").arg(e.label, e.bssid);
            m_target->addItem(lbl, e.bssid);
            ++n;
        }
    }
    const int ri = m_target->findData(was);
    if (ri >= 0)
        m_target->setCurrentIndex(ri);
    m_target->blockSignals(false);
    m_scopeInfo->setText(QStringLiteral("Scope: %1 target%2 · 10 min")
                             .arg(n).arg(n == 1 ? QString() : QStringLiteral("s")));
    if (n == 0)
        m_target->addItem(QStringLiteral("— no scope targets —"), QString());
}

void InjectTab::selectAction(int index)
{
    if (index < 0 || index >= kActionCount)
        return;
    m_action = index;
    const QString a = m_actionIds.at(index);

    const bool isSelftest = a == QLatin1String("selftest");
    const bool needsTarget = !isSelftest && a != QLatin1String("beaconflood");
    const bool needsClient = a == QLatin1String("deauth");
    const bool needsCount = a == QLatin1String("deauth") || a == QLatin1String("disassoc")
                            || a == QLatin1String("fakeauth");
    const bool needsReason = a == QLatin1String("disassoc");
    const bool needsSsid = a == QLatin1String("fakeauth") || a == QLatin1String("beaconflood");
    const bool needsSrc = a == QLatin1String("arpreplay");

    m_rowTarget->setVisible(needsTarget);
    m_rowClient->setVisible(needsClient);
    m_rowCount->setVisible(needsCount);
    m_rowReason->setVisible(needsReason);
    m_rowSsid->setVisible(needsSsid);
    m_rowSrc->setVisible(needsSrc);

    for (int i = 0; i < m_actionCards.size(); ++i)
        m_actionCards.at(i)->setChecked(i == index);

    updatePreview();
}

void InjectTab::updatePreview()
{
    const Adapter *adp = current();
    const QString iface = adp ? adp->iface : QString();
    const QString a = m_actionIds.value(m_action);
    const QString target = m_target->currentData().toString();
    const QStringList argv = previewArgv(a, iface, target, m_client->currentText(),
                                         m_count->value(), m_reason->currentData().toInt(),
                                         m_ssid->text(), m_src->text().trimmed());
    if (argv.isEmpty())
        m_preview->clear();
    else
        m_preview->setArgv(argv);
}

void InjectTab::setArmed(bool armed)
{
    if (armed) {
        if (!m_ctx->scope || m_ctx->scope->isEmpty()) {
            m_banner->show(BannerBar::Level::Error,
                           QStringLiteral("Scope is empty — add a target in the Audit tab before arming."));
            return;
        }

        const QString target = m_target->currentData().toString();
        if (target.isEmpty()) {
            m_banner->show(BannerBar::Level::Error,
                           QStringLiteral("Select a scope target before arming."));
            return;
        }
        bool okText = false;
        const QString typed = QInputDialog::getText(
            this, QStringLiteral("Arm transmission"),
            QStringLiteral("Transmitting against %1.\nType the BSSID to confirm:").arg(target),
            QLineEdit::Normal, QString(), &okText);
        if (!okText)
            return;
        if (Scope::normaliseBssid(typed) != Scope::normaliseBssid(target)) {
            m_banner->show(BannerBar::Level::Error,
                           QStringLiteral("That did not match %1 — not armed.").arg(target));
            return;
        }

        m_armed = true;
        m_disarmLeft = kDisarmSeconds;
        m_hero->setProperty("armed", true);
        m_hero->style()->unpolish(m_hero);
        m_hero->style()->polish(m_hero);
        m_armTitle->setText(QStringLiteral("ARMED"));
        m_armTitle->setStyleSheet(QStringLiteral("color:#FF453A;"));
        m_armSub->setText(target);
        m_armSub->setStyleSheet(QStringLiteral("color:#FF453A; font-family:monospace;"));
        m_armBtn->setText(QStringLiteral("DISARM"));
        m_countdown->setVisible(true);
        m_countdown->setFraction(1.0, false);
        m_countdown->setCentreText(QStringLiteral("10:00"), QStringLiteral("auto"));
        m_disarmTimer->start();
        m_banner->show(BannerBar::Level::Warning,
                       QStringLiteral("Armed for 10 minutes. Every run is scope-checked and logged."));
        m_ctx->auditUi(QStringLiteral("inject.arm"), current() ? current()->id : QString(),
                       target, QStringLiteral("C"), QStringLiteral("armed"));
    } else {
        const bool was = m_armed;
        m_armed = false;
        m_disarmTimer->stop();
        m_hero->setProperty("armed", false);
        m_hero->style()->unpolish(m_hero);
        m_hero->style()->polish(m_hero);
        m_armTitle->setText(QStringLiteral("DISARMED"));
        m_armTitle->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
        m_armSub->setText(QStringLiteral("Active transmission is blocked."));
        m_armSub->setStyleSheet(QStringLiteral("color:#6E7681;"));
        m_armBtn->setText(QStringLiteral("ARM"));
        m_countdown->setVisible(false);
        if (was)
            m_ctx->auditUi(QStringLiteral("inject.disarm"), current() ? current()->id : QString(),
                           QString(), QStringLiteral("C"), QStringLiteral("disarmed"));
    }

    if (m_ctx->events)
        emit m_ctx->events->armStateChanged(m_armed);
}

void InjectTab::tickDisarm()
{
    if (!m_armed)
        return;
    --m_disarmLeft;
    if (m_disarmLeft <= 0) {
        setArmed(false);
        m_banner->show(BannerBar::Level::Info, QStringLiteral("Auto-disarmed after 10 minutes."));
        return;
    }
    const int mm = m_disarmLeft / 60;
    const int ss = m_disarmLeft % 60;
    m_countdown->setFraction(static_cast<qreal>(m_disarmLeft) / kDisarmSeconds, false);
    m_countdown->setCentreText(QStringLiteral("%1:%2").arg(mm).arg(ss, 2, 10, QLatin1Char('0')),
                               QStringLiteral("auto"));
}

void InjectTab::run()
{
    const Adapter *a = current();
    if (!a || !m_ctx->helper) {
        m_banner->show(BannerBar::Level::Error, QStringLiteral("No adapter selected."));
        return;
    }
    const QString action = m_actionIds.value(m_action);

    if (!m_armed) {
        m_banner->show(BannerBar::Level::Error,
                       QStringLiteral("Disarmed — arm the gate before transmitting."));
        return;
    }
    if (!m_ctx->scope || m_ctx->scope->isEmpty()) {
        m_banner->show(BannerBar::Level::Error, QStringLiteral("Scope is empty — nothing can transmit."));
        return;
    }
    const QString target = m_target->currentData().toString();
    if (action != QLatin1String("selftest")) {
        if (target.isEmpty()) {
            m_banner->show(BannerBar::Level::Error, QStringLiteral("Select a scope target."));
            return;
        }
        if (!m_ctx->scope->contains(target)) {
            m_banner->show(BannerBar::Level::Error,
                           QStringLiteral("%1 is not in scope — refusing to transmit.").arg(target));
            return;
        }
    }

    QJsonObject p;
    p[QStringLiteral("usb_path")] = a->usbPath;
    p[QStringLiteral("perm_mac")] = a->permMac;
    p[QStringLiteral("action")] = action;
    p[QStringLiteral("target")] = target;
    p[QStringLiteral("client")] = m_client->currentText().trimmed();
    p[QStringLiteral("count")] = m_count->value();
    p[QStringLiteral("reason")] = m_reason->currentData().toInt();
    p[QStringLiteral("ssid")] = m_ssid->text();
    p[QStringLiteral("src")] = m_src->text().trimmed();

    m_ctx->helper->call(QStringLiteral("inject.run"), p);
    m_ctx->auditUi(QStringLiteral("inject.run"), a->id, target, QStringLiteral("T"),
                   QStringLiteral("sent"), action);
    m_console->appendLine(QStringLiteral("%1  running %2%3 on %4")
                              .arg(nowStamp(), action,
                                   target.isEmpty() ? QString() : QStringLiteral(" → %1").arg(target),
                                   a->iface));
    m_runBtn->setEnabled(false);
    m_runBtn->setText(QStringLiteral("Running…"));
}

void InjectTab::onReply(const QJsonObject &reply)
{
    m_runBtn->setEnabled(true);
    m_runBtn->setText(QStringLiteral("▶ Run"));

    const bool ok = reply.value(QStringLiteral("ok")).toBool();
    const QString out = reply.value(QStringLiteral("stdout")).toString();
    const QString err = reply.value(QStringLiteral("stderr")).toString();
    const QString error = reply.value(QStringLiteral("error")).toString();

    const auto emitBlock = [this](const QString &text) {
        const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &l : lines)
            m_console->appendLine(QStringLiteral("    %1").arg(l.trimmed()));
    };
    emitBlock(out);
    emitBlock(err);

    if (ok) {
        m_console->appendLine(QStringLiteral("%1  done").arg(nowStamp()));
        m_banner->show(BannerBar::Level::Success, QStringLiteral("Completed."));
    } else {
        m_console->appendLine(QStringLiteral("%1  FAILED: %2").arg(nowStamp(), error));
        m_banner->show(BannerBar::Level::Error,
                       QStringLiteral("Refused or failed: %1").arg(error.isEmpty() ? QStringLiteral("see output") : error));
    }
}

}
