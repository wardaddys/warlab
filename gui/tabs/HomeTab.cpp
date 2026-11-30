#include "gui/tabs/Tabs.h"
#include "gui/AppContext.h"
#include "gui/Theme.h"

#include "core/Adapter.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace wl {

namespace {

const char *const kTileQss =
    "QPushButton { background:#14171C; border:1px solid rgba(255,255,255,0.06);"
    " border-radius:14px; text-align:left; }"
    "QPushButton:hover { background:#191D24; border:1px solid rgba(255,255,255,0.12); }";

}

HomeTab::HomeTab(AppContext *ctx, QWidget *parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 28, 32, 28);
    root->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("warlab"), this);
    title->setFont(theme::uiFont(30, QFont::DemiBold, true));
    title->setStyleSheet(QStringLiteral("color:#F5F6F8;"));
    auto *tag = new QLabel(QStringLiteral("Two radios, one window. Passive by default — anything that transmits is armed first."), this);
    tag->setFont(theme::uiFont(14));
    tag->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
    root->addWidget(title);
    root->addWidget(tag);

    m_adapterSummary = new QLabel(this);
    m_adapterSummary->setTextFormat(Qt::RichText);
    m_adapterSummary->setFont(theme::uiFont(14));
    m_adapterSummary->setStyleSheet(QStringLiteral(
        "background:#14171C; border:1px solid rgba(255,255,255,0.06);"
        " border-radius:14px; padding:16px; color:#F5F6F8;"));
    root->addWidget(m_adapterSummary);

    m_hint = new QLabel(this);
    m_hint->setFont(theme::uiFont(13));
    m_hint->setStyleSheet(QStringLiteral("color:#6E7681;"));
    m_hint->setWordWrap(true);
    root->addWidget(m_hint);

    auto *grid = new QGridLayout();
    grid->setSpacing(14);

    struct Tile { const char *glyph; const char *title; const char *desc; const char *nav; };
    const Tile tiles[] = {
        {"▦", "Adapters",     "See what's plugged in",       "Adapters"},
        {"◉", "Radio",        "Mode, channel, power, MAC",   "Radio"},
        {"❉", "Scan",         "Find nearby networks",        "Scan"},
        {"⬤", "Capture",      "Record traffic to a file",    "Capture"},
        {"⚡", "Inject",       "Transmit tests — armed",      "Inject"},
        {"⌁", "Access point",  "Run an isolated lab AP",      "Access point"},
        {"☰", "Audit",        "Review the log and scope",    "Audit"},
    };
    int i = 0;
    for (const Tile &t : tiles) {
        auto *b = new QPushButton(this);
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(92);
        b->setStyleSheet(QString::fromLatin1(kTileQss));
        auto *bl = new QVBoxLayout(b);
        bl->setContentsMargins(16, 14, 16, 14);
        bl->setSpacing(4);
        auto *head = new QLabel(QStringLiteral("%1  %2").arg(QString::fromUtf8(t.glyph),
                                                             QString::fromUtf8(t.title)), b);
        head->setFont(theme::uiFont(15, QFont::DemiBold));
        head->setStyleSheet(QStringLiteral("color:#F5F6F8; background:transparent;"));
        head->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *desc = new QLabel(QString::fromUtf8(t.desc), b);
        desc->setFont(theme::uiFont(12));
        desc->setStyleSheet(QStringLiteral("color:#A3AAB5; background:transparent;"));
        desc->setAttribute(Qt::WA_TransparentForMouseEvents);
        desc->setWordWrap(true);
        bl->addWidget(head);
        bl->addWidget(desc);
        bl->addStretch(1);

        const QString nav = QString::fromUtf8(t.nav);
        connect(b, &QPushButton::clicked, this, [this, nav] {
            if (m_ctx->events)
                emit m_ctx->events->navigateRequested(nav);
        });
        grid->addWidget(b, i / 3, i % 3);
        ++i;
    }
    root->addLayout(grid);
    root->addStretch(1);

    if (m_ctx->events)
        connect(m_ctx->events, &AppEvents::adaptersChanged, this, &HomeTab::onAdaptersChanged);
    onAdaptersChanged();
}

void HomeTab::onAdaptersChanged()
{
    QStringList present;
    for (const Adapter &a : m_ctx->adapters) {
        if (a.id != QLatin1String("?") && a.present)
            present << QStringLiteral("<b style='color:#F5F6F8;'>%1</b> <span style='color:#A3AAB5;'>— %2</span>")
                           .arg(a.id, a.stateLabel());
    }
    if (present.isEmpty()) {
        m_adapterSummary->setText(QStringLiteral("<span style='color:#8E8E93;'>No adapters detected.</span>"));
        m_hint->setText(QStringLiteral("Plug in an adapter (it appears within a few seconds), then pick an action."));
    } else {
        m_adapterSummary->setText(present.join(QStringLiteral("&nbsp;&nbsp;&nbsp;·&nbsp;&nbsp;&nbsp;")));
        m_hint->setText(QStringLiteral("Pick an action to get started. Reading is one click; transmitting needs the arm gate on the Inject tab."));
    }
}

}
