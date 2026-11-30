#include "gui/tabs/Tabs.h"
#include "gui/AppContext.h"
#include "gui/Theme.h"
#include "gui/widgets/Cards.h"
#include "gui/widgets/Charts.h"
#include "gui/widgets/Controls.h"

#include "core/Adapter.h"
#include "core/HelperClient.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace wl {

namespace {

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

}

ApTab::ApTab(AppContext *ctx, QWidget *parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 22);
    root->setSpacing(16);

    auto *head = new QHBoxLayout();
    auto *titles = new QVBoxLayout();
    titles->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("Fake network"), this);
    title->setFont(theme::uiFont(22, QFont::DemiBold, true));
    title->setStyleSheet(QStringLiteral("color:#F5F6F8;"));
    auto *sub = new QLabel(QStringLiteral("Fill this in and press Start to run a safe practice WiFi network. It stays isolated — no internet behind it."), this);
    sub->setFont(theme::uiFont(13));
    sub->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
    titles->addWidget(title);
    titles->addWidget(sub);
    head->addLayout(titles);
    head->addStretch(1);
    m_adapterSel = new SegmentedControl(this);
    m_adapterSel->setOptions({QStringLiteral("A"), QStringLiteral("B")});
    head->addWidget(m_adapterSel, 0, Qt::AlignVCenter);
    head->addSpacing(8);
    m_startBtn = new QPushButton(QStringLiteral("Start"), this);
    m_startBtn->setProperty("accent", true);
    m_startBtn->setCursor(Qt::PointingHandCursor);
    head->addWidget(m_startBtn, 0, Qt::AlignVCenter);
    m_stopBtn = new QPushButton(QStringLiteral("Stop"), this);
    m_stopBtn->setProperty("ghost", true);
    m_stopBtn->setCursor(Qt::PointingHandCursor);
    m_stopBtn->setEnabled(false);
    head->addWidget(m_stopBtn, 0, Qt::AlignVCenter);
    root->addLayout(head);

    m_banner = new BannerBar(this);
    root->addWidget(m_banner);

    auto *row = new QHBoxLayout();
    row->setSpacing(16);

    QVBoxLayout *stateBody = nullptr;
    Card *stateCard = section(QStringLiteral("State"), this, &stateBody);
    m_clients = new RingGauge(stateCard);
    m_clients->setDiameter(140);
    m_clients->setColour(theme::idle());
    m_clients->setFraction(0.0, false);
    m_clients->setCentreText(QStringLiteral("off"), QStringLiteral("AP"));
    auto *ringWrap = new QHBoxLayout();
    ringWrap->addStretch(1);
    ringWrap->addWidget(m_clients);
    ringWrap->addStretch(1);
    stateBody->addLayout(ringWrap);
    m_runState = new QLabel(QStringLiteral("● not running"), stateCard);
    m_runState->setFont(theme::uiFont(13, QFont::DemiBold));
    m_runState->setStyleSheet(QStringLiteral("color:#8E8E93;"));
    m_runState->setAlignment(Qt::AlignCenter);
    stateBody->addWidget(m_runState);
    stateBody->addStretch(1);
    row->addWidget(stateCard, 1);

    auto *formsCol = new QVBoxLayout();
    formsCol->setSpacing(16);

    QVBoxLayout *netBody = nullptr;
    Card *netCard = section(QStringLiteral("Network"), this, &netBody);
    auto *netForm = new QGridLayout();
    netForm->setHorizontalSpacing(12);
    netForm->setVerticalSpacing(10);
    netForm->addWidget(fieldLabel(QStringLiteral("SSID"), netCard), 0, 0);
    m_ssid = new QLineEdit(QStringLiteral("LabNet"), netCard);
    m_ssid->setMaxLength(32);
    netForm->addWidget(m_ssid, 0, 1, 1, 3);
    netForm->addWidget(fieldLabel(QStringLiteral("Channel"), netCard), 1, 0);
    m_channel = new QComboBox(netCard);
    for (int c = 1; c <= 14; ++c)
        m_channel->addItem(QStringLiteral("%1").arg(c), c);
    m_channel->setCurrentIndex(5);
    netForm->addWidget(m_channel, 1, 1);
    netForm->addWidget(fieldLabel(QStringLiteral("Width"), netCard), 1, 2);
    m_width = new QComboBox(netCard);
    m_width->addItems({QStringLiteral("HT20"), QStringLiteral("HT40+"), QStringLiteral("HT40-")});
    netForm->addWidget(m_width, 1, 3);
    netForm->addWidget(fieldLabel(QStringLiteral("Country"), netCard), 2, 0);
    m_country = new QComboBox(netCard);
    m_country->addItems({QStringLiteral("PK"), QStringLiteral("US"), QStringLiteral("GB"),
                         QStringLiteral("DE"), QStringLiteral("00")});
    netForm->addWidget(m_country, 2, 1);
    netForm->setColumnStretch(1, 1);
    netForm->setColumnStretch(3, 1);
    netBody->addLayout(netForm);
    formsCol->addWidget(netCard);

    QVBoxLayout *secBody = nullptr;
    Card *secCard = section(QStringLiteral("Security"), this, &secBody);
    auto *secForm = new QGridLayout();
    secForm->setHorizontalSpacing(12);
    secForm->setVerticalSpacing(10);
    secForm->addWidget(fieldLabel(QStringLiteral("Mode"), secCard), 0, 0);
    m_secMode = new QComboBox(secCard);
    m_secMode->addItems({QStringLiteral("WPA2-PSK"), QStringLiteral("Open")});
    secForm->addWidget(m_secMode, 0, 1);
    secForm->addWidget(fieldLabel(QStringLiteral("Passphrase"), secCard), 1, 0);
    m_pass = new QLineEdit(QStringLiteral("lablablab"), secCard);
    m_pass->setEchoMode(QLineEdit::Password);
    secForm->addWidget(m_pass, 1, 1);
    m_hidden = new QCheckBox(QStringLiteral("Hidden SSID"), secCard);
    secForm->addWidget(m_hidden, 2, 0, 1, 2);
    secForm->setColumnStretch(1, 1);
    secBody->addLayout(secForm);
    formsCol->addWidget(secCard);

    row->addLayout(formsCol, 1);
    root->addLayout(row);

    QVBoxLayout *confBody = nullptr;
    Card *confCard = section(QStringLiteral("hostapd.conf"), this, &confBody);
    m_conf = new QPlainTextEdit(confCard);
    m_conf->setReadOnly(true);
    m_conf->setFont(theme::monoFont(12));
    m_conf->setStyleSheet(QStringLiteral("background:#0D0F13; color:#A3AAB5; border:none;"));
    m_conf->setMinimumHeight(160);
    confBody->addWidget(m_conf);
    root->addWidget(confCard, 1);

    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(1000);

    connect(m_startBtn, &QPushButton::clicked, this, &ApTab::start);
    connect(m_stopBtn, &QPushButton::clicked, this, &ApTab::stop);
    connect(m_pollTimer, &QTimer::timeout, this, &ApTab::poll);
    connect(m_secMode, &QComboBox::currentTextChanged, this, [this](const QString &m) {
        m_pass->setEnabled(m != QLatin1String("Open"));
        updatePreviewConfig();
    });
    connect(m_ssid, &QLineEdit::textChanged, this, [this] { updatePreviewConfig(); });
    connect(m_pass, &QLineEdit::textChanged, this, [this] { updatePreviewConfig(); });
    connect(m_channel, &QComboBox::currentIndexChanged, this, [this] { updatePreviewConfig(); });
    connect(m_width, &QComboBox::currentIndexChanged, this, [this] { updatePreviewConfig(); });
    connect(m_country, &QComboBox::currentIndexChanged, this, [this] { updatePreviewConfig(); });
    connect(m_hidden, &QCheckBox::toggled, this, [this] { updatePreviewConfig(); });

    if (m_ctx->events)
        connect(m_ctx->events, &AppEvents::adaptersChanged, this, &ApTab::onAdaptersChanged);
    if (m_ctx->helper)
        connect(m_ctx->helper, &HelperClient::finished, this, &ApTab::onReply);

    onAdaptersChanged();
    updatePreviewConfig();
}

const Adapter *ApTab::current() const
{
    const int i = m_adapterSel->currentIndex();
    if (i < 0 || i >= m_adapterIds.size())
        return nullptr;
    return m_ctx->adapterById(m_adapterIds.at(i));
}

void ApTab::onAdaptersChanged()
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
    const bool have = current() != nullptr;
    m_startBtn->setEnabled(have && !m_running);
    m_stopBtn->setEnabled(m_running);
    m_adapterSel->setEnabled(!m_running);
    if (!have && !m_running)
        m_banner->show(BannerBar::Level::Info, QStringLiteral("No adapter selected — plug one in to run an AP."));
    updatePreviewConfig();
}

void ApTab::updatePreviewConfig()
{

    const Adapter *a = current();
    const QString iface = a ? a->iface : QStringLiteral("<iface>");
    const int channel = m_channel->currentData().toInt();
    const QString width = m_width->currentText();
    const bool open = m_secMode->currentText() == QLatin1String("Open");
    const QString pass = m_pass->text();

    QString c;
    c += QStringLiteral("interface=%1\n").arg(iface);
    c += QStringLiteral("driver=nl80211\n");
    c += QStringLiteral("ssid=%1\n").arg(m_ssid->text());
    c += QStringLiteral("country_code=%1\n").arg(m_country->currentText());
    c += QStringLiteral("hw_mode=g\n");
    c += QStringLiteral("channel=%1\n").arg(channel);
    c += QStringLiteral("ieee80211n=1\n");
    c += QStringLiteral("ht_capab=%1\n")
             .arg(width == QLatin1String("HT40+") ? QStringLiteral("[HT40+][SHORT-GI-20]")
                  : width == QLatin1String("HT40-") ? QStringLiteral("[HT40-][SHORT-GI-20]")
                                                    : QStringLiteral("[SHORT-GI-20]"));
    c += QStringLiteral("ignore_broadcast_ssid=%1\n").arg(m_hidden->isChecked() ? 1 : 0);
    c += QStringLiteral("wmm_enabled=1\n");
    c += QStringLiteral("auth_algs=1\n");
    if (open || pass.isEmpty()) {
        c += QStringLiteral("wpa=0\n");
    } else {
        c += QStringLiteral("wpa=2\n");
        c += QStringLiteral("wpa_key_mgmt=WPA-PSK\n");
        c += QStringLiteral("rsn_pairwise=CCMP\n");
        c += QStringLiteral("wpa_passphrase=%1\n").arg(pass);
    }
    m_conf->setPlainText(c);
}

void ApTab::start()
{
    const Adapter *a = current();
    if (!a || !m_ctx->helper)
        return;
    const QString ssid = m_ssid->text();
    if (ssid.isEmpty()) {
        m_banner->show(BannerBar::Level::Error, QStringLiteral("SSID is required."));
        return;
    }
    const bool open = m_secMode->currentText() == QLatin1String("Open");
    const QString pass = open ? QString() : m_pass->text();
    if (!open && (pass.size() < 8 || pass.size() > 63)) {
        m_banner->show(BannerBar::Level::Error, QStringLiteral("WPA2 passphrase must be 8–63 characters."));
        return;
    }

    QJsonObject p;
    p[QStringLiteral("usb_path")] = a->usbPath;
    p[QStringLiteral("perm_mac")] = a->permMac;
    p[QStringLiteral("ssid")] = ssid;
    p[QStringLiteral("passphrase")] = pass;
    p[QStringLiteral("channel")] = m_channel->currentData().toInt();
    p[QStringLiteral("width")] = m_width->currentText();
    p[QStringLiteral("country")] = m_country->currentText();
    p[QStringLiteral("hidden")] = m_hidden->isChecked();

    m_ctx->helper->call(QStringLiteral("ap.start"), p);
    m_ctx->auditUi(QStringLiteral("ap.start"), a->id, ssid, QStringLiteral("T"), QStringLiteral("sent"));
    m_startBtn->setEnabled(false);
    m_startBtn->setText(QStringLiteral("Starting…"));
    m_banner->show(BannerBar::Level::Info,
                   QStringLiteral("Starting AP \"%1\" on %2 — authenticate if prompted.").arg(ssid, a->id));
}

void ApTab::stop()
{
    const Adapter *a = current();
    if (!m_ctx->helper)
        return;
    QJsonObject p;
    if (a) {
        p[QStringLiteral("usb_path")] = a->usbPath;
        p[QStringLiteral("perm_mac")] = a->permMac;
    }
    m_ctx->helper->call(QStringLiteral("ap.stop"), p);
    m_ctx->auditUi(QStringLiteral("ap.stop"), a ? a->id : QString(), m_ssid->text(),
                   QStringLiteral("C"), QStringLiteral("sent"));
    m_stopBtn->setEnabled(false);
    m_stopBtn->setText(QStringLiteral("Stopping…"));
}

void ApTab::poll()
{
    const Adapter *a = current();
    if (!m_running || !a || !m_ctx->helper)
        return;
    if (m_ctx->helper->busy())
        return;
    QJsonObject p;
    p[QStringLiteral("usb_path")] = a->usbPath;
    m_ctx->helper->call(QStringLiteral("ap.status"), p);
}

void ApTab::onReply(const QString &action, const QJsonObject &reply)
{
    const bool ok = reply.value(QStringLiteral("ok")).toBool();
    const QJsonObject data = reply.value(QStringLiteral("data")).toObject();

    if (action == QLatin1String("ap.start")) {
        m_startBtn->setText(QStringLiteral("Start"));
        if (data.contains(QStringLiteral("config")))
            m_conf->setPlainText(data.value(QStringLiteral("config")).toString());
        if (!ok) {
            m_startBtn->setEnabled(current() != nullptr);
            m_banner->show(BannerBar::Level::Error,
                           QStringLiteral("AP failed to start: %1")
                               .arg(reply.value(QStringLiteral("error")).toString(QStringLiteral("unknown error"))));
            return;
        }
        m_running = true;
        m_runState->setText(QStringLiteral("● running"));
        m_runState->setStyleSheet(QStringLiteral("color:#30D158;"));
        m_clients->setColour(theme::success());
        m_clients->setFraction(1.0, true);
        m_clients->setCentreText(QStringLiteral("LIVE"), QStringLiteral("AP"));
        m_banner->show(BannerBar::Level::Success,
                       QStringLiteral("AP \"%1\" is up on 10.10.10.1/24 (isolated, no NAT).")
                           .arg(data.value(QStringLiteral("ssid")).toString(m_ssid->text())));
        m_pollTimer->start();
        onAdaptersChanged();
        return;
    }

    if (action == QLatin1String("ap.stop")) {
        m_pollTimer->stop();
        m_running = false;
        m_stopBtn->setText(QStringLiteral("Stop"));
        m_runState->setText(QStringLiteral("● not running"));
        m_runState->setStyleSheet(QStringLiteral("color:#8E8E93;"));
        m_clients->setColour(theme::idle());
        m_clients->setFraction(0.0, true);
        m_clients->setCentreText(QStringLiteral("off"), QStringLiteral("AP"));
        m_banner->show(BannerBar::Level::Info, QStringLiteral("AP stopped; adapter returned to managed mode."));
        onAdaptersChanged();
        return;
    }

    if (action == QLatin1String("ap.status")) {
        if (!ok)
            return;
        const bool running = data.value(QStringLiteral("running")).toBool();
        if (!running && m_running) {
            m_pollTimer->stop();
            m_running = false;
            m_runState->setText(QStringLiteral("● stopped unexpectedly"));
            m_runState->setStyleSheet(QStringLiteral("color:#FF9F0A;"));
            m_clients->setColour(theme::idle());
            m_clients->setFraction(0.0, true);
            m_clients->setCentreText(QStringLiteral("off"), QStringLiteral("AP"));
            m_banner->show(BannerBar::Level::Warning, QStringLiteral("hostapd exited. Check the config and try again."));
            onAdaptersChanged();
        }
        return;
    }
}

}
