#include "gui/tabs/Tabs.h"
#include "gui/AppContext.h"
#include "gui/Theme.h"
#include "gui/widgets/Cards.h"
#include "gui/widgets/Controls.h"

#include "core/AdapterRegistry.h"

#include <QFontMetricsF>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSet>
#include <QVBoxLayout>

#include <algorithm>

namespace wl {

namespace {

enum class ChipKind { On, Off, Fact };

QLabel *chip(const QString &text, ChipKind kind, const QString &tip, QWidget *parent)
{
    auto *l = new QLabel(text, parent);
    l->setFont(theme::uiFont(12, QFont::DemiBold));
    l->setToolTip(tip);
    switch (kind) {
    case ChipKind::On:
        l->setStyleSheet(QStringLiteral("color:#F5F6F8; background: rgba(34,211,238,0.14);"
                                        "border: 1px solid rgba(34,211,238,0.45);"
                                        "border-radius: 6px; padding: 3px 9px;"));
        break;
    case ChipKind::Off: {
        l->setStyleSheet(QStringLiteral("color:#6E7681; background: transparent;"
                                        "border: 1px solid rgba(255,255,255,0.08);"
                                        "border-radius: 6px; padding: 3px 9px;"));

        QFont f = l->font();
        f.setStrikeOut(true);
        l->setFont(f);
        break;
    }
    case ChipKind::Fact:
        l->setStyleSheet(QStringLiteral("color:#A3AAB5; background: rgba(255,255,255,0.04);"
                                        "border: 1px solid rgba(255,255,255,0.10);"
                                        "border-radius: 6px; padding: 3px 9px;"));
        break;
    }
    return l;
}

ChipKind onOff(bool on) { return on ? ChipKind::On : ChipKind::Off; }

QString channelRanges(const QStringList &channels)
{
    QList<int> n;
    for (const QString &c : channels)
        n << c.toInt();
    std::sort(n.begin(), n.end());
    QStringList parts;
    for (int i = 0; i < n.size();) {
        int j = i;
        while (j + 1 < n.size() && n[j + 1] == n[j] + 1)
            ++j;
        parts << (j > i ? QStringLiteral("%1–%2").arg(n[i]).arg(n[j]) : QString::number(n[i]));
        i = j + 1;
    }
    return parts.join(QLatin1Char(','));
}

QLabel *sectionLabel(const QString &text, QWidget *parent)
{
    auto *l = new QLabel(text.toUpper(), parent);
    l->setFont(theme::uiFont(12, QFont::DemiBold));
    l->setStyleSheet(QStringLiteral("color: #6E7681;"));
    return l;
}

}

AdaptersTab::AdaptersTab(AppContext *ctx, QWidget *parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    outer->addWidget(scroll);

    auto *page = new QWidget(scroll);
    scroll->setWidget(page);

    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(24, 22, 24, 24);
    v->setSpacing(16);

    auto *head = new QHBoxLayout();
    auto *titles = new QVBoxLayout();
    titles->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("My adapters"), page);
    title->setFont(theme::uiFont(22, QFont::DemiBold, true));
    title->setStyleSheet(QStringLiteral("color: #F5F6F8;"));
    auto *sub = new QLabel(QStringLiteral("Your two WiFi sticks. Each one is remembered by its USB port and permanent MAC, so the names never shuffle."), page);
    sub->setFont(theme::uiFont(13));
    sub->setStyleSheet(QStringLiteral("color: #A3AAB5;"));
    titles->addWidget(title);
    titles->addWidget(sub);
    head->addLayout(titles);
    head->addStretch(1);
    auto *refreshBtn = new QPushButton(QStringLiteral("Refresh"), page);
    refreshBtn->setCursor(Qt::PointingHandCursor);
    refreshBtn->setToolTip(QStringLiteral("Re-read sysfs and iw now (Ctrl+R). Read-only."));
    head->addWidget(refreshBtn, 0, Qt::AlignTop);
    v->addLayout(head);

    m_banner = new BannerBar(page);
    v->addWidget(m_banner);

    m_cardRow = new QHBoxLayout();
    m_cardRow->setSpacing(16);
    v->addLayout(m_cardRow);
    cardFor(QStringLiteral("A"));
    cardFor(QStringLiteral("B"));

    m_capTitle = sectionLabel(QStringLiteral("Capability"), page);
    v->addWidget(m_capTitle);
    m_chipRow = new QHBoxLayout();
    m_chipRow->setSpacing(6);
    v->addLayout(m_chipRow);
    m_factRow = new QHBoxLayout();
    m_factRow->setSpacing(6);
    v->addLayout(m_factRow);

    m_rawTitle = sectionLabel(QStringLiteral("iw phy — info"), page);
    v->addWidget(m_rawTitle);
    m_raw = new QPlainTextEdit(page);
    m_raw->setReadOnly(true);
    m_raw->setFont(theme::monoFont(12));
    m_raw->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_raw->setTabStopDistance(QFontMetricsF(m_raw->font()).horizontalAdvance(QLatin1Char(' ')) * 4);
    m_raw->setMinimumHeight(260);
    m_raw->setMaximumBlockCount(4000);
    m_raw->setAccessibleName(QStringLiteral("Raw iw phy capability output"));
    m_raw->setStyleSheet(QStringLiteral("QPlainTextEdit { background: #0D0F13; color: #A3AAB5;"
                                        "border: 1px solid rgba(255,255,255,0.06);"
                                        "border-radius: 10px; padding: 8px; }"));
    v->addWidget(m_raw, 1);

    connect(refreshBtn, &QPushButton::clicked, this, [this] {
        if (m_ctx->events)
            emit m_ctx->events->refreshRequested();
    });
    if (m_ctx->events)
        connect(m_ctx->events, &AppEvents::adaptersChanged, this, [this] {
            m_scanned = true;
            refresh();
        });

    refresh();
}

AdapterCard *AdaptersTab::cardFor(const QString &id)
{
    for (AdapterCard *c : std::as_const(m_cards)) {
        if (c->adapterId() == id)
            return c;
    }
    auto *card = new AdapterCard(id, this);
    connect(card, &AdapterCard::detailsRequested, this, [this](const QString &which) {
        m_selected = which;
        refresh();
    });

    int at = 0;
    while (at < m_cards.size() && m_cards[at]->adapterId() < id)
        ++at;
    m_cards.insert(at, card);
    m_cardRow->insertWidget(at, card, 1);
    return card;
}

void AdaptersTab::refresh()
{
    const QVector<Adapter> &adapters = m_ctx->adapters;

    for (const Adapter &a : adapters) {
        if (a.id != QLatin1String("?"))
            cardFor(a.id);
    }

    QSet<QString> presentNow;
    for (AdapterCard *card : std::as_const(m_cards)) {
        const QString id = card->adapterId();
        if (const Adapter *a = m_ctx->adapterById(id)) {
            card->setAdapter(*a);
            presentNow.insert(id);
        } else {
            const KnownAdapter *k = m_ctx->registry ? m_ctx->registry->knownById(id) : nullptr;
            card->setAbsent(k ? k->usbPath : QString(), k ? k->permMac : QString());
        }
    }

    if (m_haveBaseline) {
        for (const QString &id : presentNow - m_present) {
            const Adapter *a = m_ctx->adapterById(id);
            m_ctx->auditUi(QStringLiteral("adapter.appeared"), id, a ? a->permMac : QString(),
                           QStringLiteral("P"), QStringLiteral("ok"),
                           a ? QStringLiteral("%1 on USB %2").arg(a->iface, a->usbPath) : QString());
        }
        for (const QString &id : m_present - presentNow) {
            const KnownAdapter *k = m_ctx->registry ? m_ctx->registry->knownById(id) : nullptr;
            m_ctx->auditUi(QStringLiteral("adapter.removed"), id, k ? k->permMac : QString(),
                           QStringLiteral("P"), QStringLiteral("ok"),
                           k ? QStringLiteral("was on USB %1").arg(k->usbPath) : QString());
        }
    }
    m_present = presentNow;

    m_haveBaseline = m_scanned;

    int unidentified = 0;
    for (const Adapter &a : adapters) {
        if (a.id == QLatin1String("?"))
            ++unidentified;
    }
    if (unidentified > 0)
        m_banner->show(BannerBar::Level::Warning,
                       QStringLiteral("%1 USB Wi-Fi adapter(s) without a readable permanent MAC — "
                                      "not lettered, so they cannot be told apart safely.")
                           .arg(unidentified));
    else if (presentNow.isEmpty())
        m_banner->show(BannerBar::Level::Info,
                       QStringLiteral("No lab adapter found. Plug A or B in — the card keeps its letter."));
    else
        m_banner->dismiss();

    if (!presentNow.contains(m_selected)) {
        m_selected.clear();
        for (AdapterCard *c : std::as_const(m_cards)) {
            if (presentNow.contains(c->adapterId())) {
                m_selected = c->adapterId();
                break;
            }
        }
    }
    showCapabilities(m_ctx->adapterById(m_selected));
}

void AdaptersTab::showCapabilities(const Adapter *a)
{
    for (QHBoxLayout *row : {m_chipRow, m_factRow}) {
        while (QLayoutItem *item = row->takeAt(0)) {
            delete item->widget();
            delete item;
        }
    }

    if (!a) {
        m_capTitle->setText(QStringLiteral("CAPABILITY"));
        m_rawTitle->setText(QStringLiteral("IW PHY — INFO"));
        if (m_rawPhy != QLatin1String("-")) {
            m_raw->setPlainText(QStringLiteral("No adapter present."));
            m_rawPhy = QStringLiteral("-");
        }
        return;
    }

    m_capTitle->setText(QStringLiteral("CAPABILITY · ADAPTER %1 · press Details on a card to switch").arg(a->id));

    auto has = [&](const char *mode) { return a->modes.contains(QLatin1String(mode)); };
    const bool fixedRate = a->driver == QLatin1String("rtl8xxxu");
    m_chipRow->addWidget(chip(QStringLiteral("managed"), onOff(has("managed")),
                              QStringLiteral("Station mode"), this));
    m_chipRow->addWidget(chip(QStringLiteral("AP"), onOff(has("AP")),
                              QStringLiteral("Access-point mode (hostapd, Phase 6)"), this));
    m_chipRow->addWidget(chip(QStringLiteral("monitor"), onOff(has("monitor")),
                              QStringLiteral("mac80211 software monitor vif (PLAN F2)"), this));
    m_chipRow->addWidget(chip(QStringLiteral("HT40"), onOff(a->ht40),
                              QStringLiteral("HT20/HT40 capability bit"), this));
    m_chipRow->addWidget(chip(fixedRate ? QStringLiteral("injection · fixed-rate")
                                        : QStringLiteral("injection"),
                              onOff(has("monitor")),
                              fixedRate ? QStringLiteral("rtl8xxxu ignores the radiotap rate (PLAN F4)")
                                        : QStringLiteral("Via monitor mode"),
                              this));
    m_chipRow->addStretch(1);

    m_factRow->addWidget(chip(a->interfaceCombos ? QStringLiteral("multi-vif")
                                                 : QStringLiteral("one vif per phy"),
                              ChipKind::Fact,
                              QStringLiteral("No interface combinations: flip the type, never add mon0 (PLAN F3)"),
                              this));
    if (!a->bands.isEmpty())
        m_factRow->addWidget(chip(QStringLiteral("%1 · ch %2").arg(a->bands.join(QStringLiteral(" + ")),
                                                                   channelRanges(a->channels)),
                                  ChipKind::Fact, QStringLiteral("Usable channels (PLAN F7)"), this));
    if (!a->noIrChannels.isEmpty())
        m_factRow->addWidget(chip(QStringLiteral("no-IR ch %1").arg(channelRanges(a->noIrChannels)),
                                  ChipKind::Fact,
                                  QStringLiteral("Receive only on these channels; the app never transmits there"),
                                  this));
    if (a->maxTxPowerDbm > 0)
        m_factRow->addWidget(chip(QStringLiteral("max %1 dBm").arg(a->maxTxPowerDbm), ChipKind::Fact,
                                  QStringLiteral("Highest per-channel TX power the phy reports"), this));
    if (!a->regDomain.isEmpty())
        m_factRow->addWidget(chip(QStringLiteral("reg %1").arg(a->regDomain), ChipKind::Fact,
                                  QStringLiteral("Effective regulatory domain — shown, never changed (PLAN F8)"),
                                  this));
    m_factRow->addStretch(1);

    m_rawTitle->setText(QStringLiteral("IW PHY %1 INFO · ADAPTER %2").arg(a->phy.toUpper(), a->id));

    const QString key = a->phy + QLatin1Char('|') + QString::number(qHash(a->rawPhyInfo));
    if (key != m_rawPhy) {
        const int pos = m_raw->verticalScrollBar()->value();
        const bool samePhy = m_rawPhy.section(QLatin1Char('|'), 0, 0) == a->phy;
        m_raw->setPlainText(a->rawPhyInfo.isEmpty() ? QStringLiteral("(iw phy %1 info returned nothing)").arg(a->phy)
                                                    : a->rawPhyInfo);
        if (samePhy)
            m_raw->verticalScrollBar()->setValue(pos);
        m_rawPhy = key;
    }
}

}
