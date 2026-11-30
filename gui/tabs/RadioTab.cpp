#include "gui/tabs/Tabs.h"
#include "gui/AppContext.h"
#include "gui/Theme.h"
#include "gui/widgets/Cards.h"
#include "gui/widgets/Charts.h"
#include "gui/widgets/Controls.h"

#include "core/Adapter.h"
#include "core/HelperClient.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSlider>
#include <QVBoxLayout>

#include <algorithm>

namespace wl {

namespace {

const char *const kTypeLabels[] = {"managed", "monitor", "AP", "IBSS"};
const char *const kTypeArgs[]   = {"managed", "monitor", "__ap", "ibss"};

int typeIndexFor(const QString &t)
{
    if (t == QLatin1String("monitor")) return 1;
    if (t == QLatin1String("AP") || t == QLatin1String("__ap")) return 2;
    if (t == QLatin1String("ibss") || t == QLatin1String("IBSS")) return 3;
    return 0;
}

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

RadioTab::RadioTab(AppContext *ctx, QWidget *parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 22);
    root->setSpacing(16);

    auto *head = new QHBoxLayout();
    auto *titles = new QVBoxLayout();
    titles->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("Radio setup"), this);
    title->setFont(theme::uiFont(22, QFont::DemiBold, true));
    title->setStyleSheet(QStringLiteral("color:#F5F6F8;"));
    auto *sub = new QLabel(QStringLiteral("Change a stick's mode, channel, power, and MAC. Review the change, then apply it."), this);
    sub->setFont(theme::uiFont(13));
    sub->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
    titles->addWidget(title);
    titles->addWidget(sub);
    head->addLayout(titles);
    head->addStretch(1);

    m_adapterSel = new SegmentedControl(this);
    m_adapterSel->setOptions({QStringLiteral("A"), QStringLiteral("B")});
    head->addWidget(m_adapterSel, 0, Qt::AlignVCenter);
    m_pending = new QLabel(this);
    m_pending->setFont(theme::uiFont(12, QFont::DemiBold));
    m_pending->setStyleSheet(QStringLiteral("color:#FF9F0A;"));
    head->addSpacing(10);
    head->addWidget(m_pending, 0, Qt::AlignVCenter);
    root->addLayout(head);

    m_banner = new BannerBar(this);
    root->addWidget(m_banner);

    auto *row1 = new QHBoxLayout();
    row1->setSpacing(16);

    QVBoxLayout *chBody = nullptr;
    Card *chCard = section(QStringLiteral("Channel"), this, &chBody);
    m_dial = new ChannelDial(chCard);
    m_dial->setDiameter(190);
    auto *dialWrap = new QHBoxLayout();
    dialWrap->addStretch(1);
    dialWrap->addWidget(m_dial);
    dialWrap->addStretch(1);
    chBody->addLayout(dialWrap);
    chBody->addWidget(fieldLabel(QStringLiteral("Width"), chCard));
    m_widthSel = new SegmentedControl(chCard);
    m_widthSel->setOptions({QStringLiteral("HT20"), QStringLiteral("HT40+"), QStringLiteral("HT40-")});
    chBody->addWidget(m_widthSel, 0, Qt::AlignLeft);
    row1->addWidget(chCard, 1);

    QVBoxLayout *pwBody = nullptr;
    Card *pwCard = section(QStringLiteral("Power"), this, &pwBody);
    m_powerGauge = new ArcGauge(pwCard);
    m_powerGauge->setRange(0, 20);
    m_powerGauge->setUnit(QStringLiteral("dBm"));
    m_powerGauge->setCaption(QStringLiteral("TX POWER"));
    m_powerGauge->setDiameter(140);
    auto *gWrap = new QHBoxLayout();
    gWrap->addStretch(1);
    gWrap->addWidget(m_powerGauge);
    gWrap->addStretch(1);
    pwBody->addLayout(gWrap);
    m_powerSlider = new QSlider(Qt::Horizontal, pwCard);
    m_powerSlider->setRange(0, 20);
    m_powerSlider->setValue(20);
    pwBody->addWidget(m_powerSlider);
    pwBody->addWidget(fieldLabel(QStringLiteral("Regulatory domain"), pwCard));
    m_reg = new QComboBox(pwCard);
    m_reg->addItems({QStringLiteral("00"), QStringLiteral("PK"), QStringLiteral("US"),
                     QStringLiteral("GB"), QStringLiteral("DE"), QStringLiteral("JP")});
    m_reg->setToolTip(QStringLiteral("Effective domain is shown; the app never changes it silently (PLAN F8)"));
    pwBody->addWidget(m_reg, 0, Qt::AlignLeft);
    pwBody->addStretch(1);
    row1->addWidget(pwCard, 1);
    root->addLayout(row1, 1);

    QVBoxLayout *ifBody = nullptr;
    Card *ifCard = section(QStringLiteral("Interface"), this, &ifBody);
    auto *typeRow = new QHBoxLayout();
    typeRow->addWidget(fieldLabel(QStringLiteral("Type"), ifCard));
    m_typeSel = new SegmentedControl(ifCard);
    m_typeSel->setOptions({QStringLiteral("managed"), QStringLiteral("monitor"),
                           QStringLiteral("AP"), QStringLiteral("IBSS")});
    typeRow->addWidget(m_typeSel);
    typeRow->addStretch(1);
    m_stateLabel = new QLabel(QStringLiteral("—"), ifCard);
    m_stateLabel->setFont(theme::uiFont(13, QFont::DemiBold));
    typeRow->addWidget(m_stateLabel);
    ifBody->addLayout(typeRow);

    auto *macRow = new QHBoxLayout();
    macRow->addWidget(fieldLabel(QStringLiteral("MAC"), ifCard));
    m_mac = new QLineEdit(ifCard);
    m_mac->setFont(theme::monoFont(13));
    m_mac->setMaximumWidth(200);
    static const QRegularExpression macRe(QStringLiteral("([0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}"));
    m_mac->setValidator(new QRegularExpressionValidator(macRe, m_mac));
    macRow->addWidget(m_mac);
    auto *restore = new QPushButton(QStringLiteral("Restore permanent"), ifCard);
    restore->setProperty("ghost", true);
    restore->setCursor(Qt::PointingHandCursor);
    macRow->addWidget(restore);
    macRow->addStretch(1);
    ifBody->addLayout(macRow);
    root->addWidget(ifCard);

    m_preview = new CommandPreview(this);
    root->addWidget(m_preview);

    auto *actions = new QHBoxLayout();
    actions->addStretch(1);
    m_revertBtn = new QPushButton(QStringLiteral("Revert"), this);
    m_revertBtn->setProperty("ghost", true);
    m_revertBtn->setCursor(Qt::PointingHandCursor);
    m_applyBtn = new QPushButton(QStringLiteral("Apply  ⌘↵"), this);
    m_applyBtn->setProperty("accent", true);
    m_applyBtn->setCursor(Qt::PointingHandCursor);
    actions->addWidget(m_revertBtn);
    actions->addWidget(m_applyBtn);
    root->addLayout(actions);

    connect(m_adapterSel, &SegmentedControl::currentChanged, this, [this] { reloadFromAdapter(); });
    connect(m_dial, &ChannelDial::channelChanged, this, [this] { markDirty(); });
    connect(m_widthSel, &SegmentedControl::currentChanged, this, [this] { markDirty(); });
    connect(m_powerSlider, &QSlider::valueChanged, this, [this](int v) {
        m_powerGauge->setValue(v);
        markDirty();
    });
    connect(m_reg, &QComboBox::currentTextChanged, this, [this] { markDirty(); });
    connect(m_mac, &QLineEdit::textEdited, this, [this] { markDirty(); });
    connect(m_typeSel, &SegmentedControl::currentChanged, this, [this](int i) {
        if (i == 1)
            m_banner->show(BannerBar::Level::Warning,
                           QStringLiteral("Monitor mode drops any association on this adapter. "
                                          "Receive only — injection is a separate, armed action."));
        else
            m_banner->dismiss();
        markDirty();
    });
    connect(restore, &QPushButton::clicked, this, [this] {
        if (const Adapter *a = current()) {
            m_mac->setText(a->permMac);
            markDirty();
        }
    });
    connect(m_revertBtn, &QPushButton::clicked, this, [this] { revert(); });
    connect(m_applyBtn, &QPushButton::clicked, this, [this] { apply(); });

    if (m_ctx->events)
        connect(m_ctx->events, &AppEvents::adaptersChanged, this, &RadioTab::onAdaptersChanged);
    if (m_ctx->helper)
        connect(m_ctx->helper, &HelperClient::finished, this, [this](const QString &action, const QJsonObject &reply) {
            if (!action.startsWith(QLatin1String("radio.")))
                return;
            const bool ok = reply.value(QStringLiteral("ok")).toBool();
            if (!ok)
                m_banner->show(BannerBar::Level::Error,
                               QStringLiteral("%1: %2").arg(action, reply.value(QStringLiteral("error")).toString()));
        });

    onAdaptersChanged();
}

const Adapter *RadioTab::current() const
{
    const int i = m_adapterSel->currentIndex();
    if (i < 0 || i >= m_adapterIds.size())
        return nullptr;
    return m_ctx->adapterById(m_adapterIds.at(i));
}

void RadioTab::onAdaptersChanged()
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
    m_applyBtn->setEnabled(have);
    m_revertBtn->setEnabled(have);
    if (!have) {
        m_banner->show(BannerBar::Level::Info, QStringLiteral("No adapter selected — plug one in to change its radio."));
        m_preview->clear();
        return;
    }
    if (!m_dirty)
        reloadFromAdapter();
}

void RadioTab::reloadFromAdapter()
{
    const Adapter *a = current();
    if (!a)
        return;
    m_loading = true;
    m_dial->setLegalChannels(a->channels);
    m_dial->setChannel(a->channel > 0 ? a->channel : 6);
    const int w = a->width == QLatin1String("HT40+") ? 1 : a->width == QLatin1String("HT40-") ? 2 : 0;
    m_widthSel->setCurrentIndex(w);
    const int p = a->maxTxPowerDbm > 0 ? a->maxTxPowerDbm : 20;
    m_powerSlider->setRange(0, p);
    m_powerGauge->setRange(0, p);
    const int cur = a->txPowerDbm > 0 ? qRound(a->txPowerDbm) : p;
    m_powerSlider->setValue(cur);
    m_powerGauge->setValue(cur, false);
    m_typeSel->setCurrentIndex(typeIndexFor(a->type));
    m_mac->setText(a->currentMac);
    if (!a->regDomain.isEmpty()) {
        int ri = m_reg->findText(a->regDomain);
        if (ri < 0) { m_reg->addItem(a->regDomain); ri = m_reg->findText(a->regDomain); }
        m_reg->setCurrentIndex(ri);
    }
    m_stateLabel->setText(a->up ? QStringLiteral("● Up") : QStringLiteral("○ Down"));
    m_stateLabel->setStyleSheet(a->up ? QStringLiteral("color:#30D158;") : QStringLiteral("color:#FF9F0A;"));
    m_loading = false;
    m_dirty = false;
    m_pending->clear();
    m_banner->dismiss();
    updatePreview();
}

void RadioTab::markDirty()
{
    if (m_loading)
        return;
    m_dirty = true;
    updatePreview();
}

void RadioTab::updatePreview()
{
    const Adapter *a = current();
    if (!a) {
        m_preview->clear();
        m_pending->clear();
        return;
    }
    const QString helper = m_ctx->helper ? m_ctx->helper->helperPath() : QStringLiteral("warlab-helper");

    int pending = 0;
    QStringList firstArgv;
    auto note = [&](const QString &action, const QJsonObject &p) {
        ++pending;
        if (firstArgv.isEmpty())
            firstArgv = HelperClient::argvFor(helper, action, p);
    };

    QJsonObject base;
    base[QStringLiteral("usb_path")] = a->usbPath;
    base[QStringLiteral("perm_mac")] = a->permMac;

    if (m_typeSel->currentIndex() != typeIndexFor(a->type)) {
        QJsonObject p = base;
        p[QStringLiteral("type")] = QString::fromLatin1(kTypeArgs[m_typeSel->currentIndex()]);
        note(QStringLiteral("radio.set_type"), p);
    }
    const int wantWidth = m_widthSel->currentIndex();
    const QString widthStr = wantWidth == 1 ? QStringLiteral("HT40+") : wantWidth == 2 ? QStringLiteral("HT40-") : QStringLiteral("HT20");
    if (m_dial->channel() != a->channel || widthStr != a->width) {
        QJsonObject p = base;
        p[QStringLiteral("channel")] = m_dial->channel();
        p[QStringLiteral("width")] = widthStr;
        note(QStringLiteral("radio.set_channel"), p);
    }
    if (m_powerSlider->value() != qRound(a->txPowerDbm)) {
        QJsonObject p = base;
        p[QStringLiteral("dbm")] = m_powerSlider->value();
        note(QStringLiteral("radio.set_txpower"), p);
    }
    if (m_mac->text().trimmed().toLower() != a->currentMac.toLower() && !m_mac->text().trimmed().isEmpty()) {
        QJsonObject p = base;
        p[QStringLiteral("mac")] = m_mac->text().trimmed().toLower();
        note(QStringLiteral("radio.set_mac"), p);
    }
    if (m_reg->currentText() != a->regDomain) {
        QJsonObject p = base;
        p[QStringLiteral("country")] = m_reg->currentText();
        note(QStringLiteral("radio.set_regdomain"), p);
    }

    if (pending == 0) {
        m_preview->clear();
        m_pending->clear();
    } else {
        m_preview->setArgv(firstArgv);
        m_pending->setText(QStringLiteral("● %1 pending change%2").arg(pending).arg(pending == 1 ? QString() : QStringLiteral("s")));
    }
}

void RadioTab::apply()
{
    const Adapter *a = current();
    if (!a || !m_ctx->helper)
        return;

    QJsonObject base;
    base[QStringLiteral("usb_path")] = a->usbPath;
    base[QStringLiteral("perm_mac")] = a->permMac;
    int sent = 0;

    if (m_typeSel->currentIndex() != typeIndexFor(a->type)) {
        QJsonObject p = base;
        p[QStringLiteral("type")] = QString::fromLatin1(kTypeArgs[m_typeSel->currentIndex()]);
        m_ctx->helper->call(QStringLiteral("radio.set_type"), p);
        m_ctx->auditUi(QStringLiteral("radio.set_type"), a->id, QString::fromLatin1(kTypeArgs[m_typeSel->currentIndex()]),
                       QStringLiteral("C"), QStringLiteral("sent"));
        ++sent;
    }
    const int wantWidth = m_widthSel->currentIndex();
    const QString widthStr = wantWidth == 1 ? QStringLiteral("HT40+") : wantWidth == 2 ? QStringLiteral("HT40-") : QStringLiteral("HT20");
    if (m_dial->channel() != a->channel || widthStr != a->width) {
        QJsonObject p = base;
        p[QStringLiteral("channel")] = m_dial->channel();
        p[QStringLiteral("width")] = widthStr;
        m_ctx->helper->call(QStringLiteral("radio.set_channel"), p);
        m_ctx->auditUi(QStringLiteral("radio.set_channel"), a->id, QString::number(m_dial->channel()),
                       QStringLiteral("C"), QStringLiteral("sent"));
        ++sent;
    }
    if (m_powerSlider->value() != qRound(a->txPowerDbm)) {
        QJsonObject p = base;
        p[QStringLiteral("dbm")] = m_powerSlider->value();
        m_ctx->helper->call(QStringLiteral("radio.set_txpower"), p);
        ++sent;
    }
    if (m_mac->text().trimmed().toLower() != a->currentMac.toLower() && !m_mac->text().trimmed().isEmpty()) {
        QJsonObject p = base;
        p[QStringLiteral("mac")] = m_mac->text().trimmed().toLower();
        m_ctx->helper->call(QStringLiteral("radio.set_mac"), p);
        m_ctx->auditUi(QStringLiteral("radio.set_mac"), a->id, m_mac->text().trimmed().toLower(),
                       QStringLiteral("C"), QStringLiteral("sent"));
        ++sent;
    }
    if (m_reg->currentText() != a->regDomain) {
        QJsonObject p = base;
        p[QStringLiteral("country")] = m_reg->currentText();
        m_ctx->helper->call(QStringLiteral("radio.set_regdomain"), p);
        ++sent;
    }

    if (sent == 0) {
        m_banner->show(BannerBar::Level::Info, QStringLiteral("Nothing staged — the radio already matches."));
        return;
    }
    m_banner->show(BannerBar::Level::Success,
                   QStringLiteral("Applying %1 change%2 via the helper — authenticate if prompted.")
                       .arg(sent).arg(sent == 1 ? QString() : QStringLiteral("s")));
    m_dirty = false;
    m_pending->clear();

}

void RadioTab::revert()
{
    reloadFromAdapter();
}

}
