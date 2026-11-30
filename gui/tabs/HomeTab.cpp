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
    " border-radius:14px; text-align:left; min-height:84px; padding:0px; }"
    "QPushButton:hover { background:#191D24; border:1px solid rgba(255,255,255,0.12); }";

}

HomeTab::HomeTab(AppContext *ctx, QWidget *parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 28, 32, 28);
    root->setSpacing(18);

    auto *title = new QLabel(QStringLiteral("What do you want to do?"), this);
    title->setFont(theme::uiFont(30, QFont::DemiBold, true));
    title->setStyleSheet(QStringLiteral("color:#F5F6F8;"));
    auto *tag = new QLabel(QStringLiteral("Pick a task below. The app handles the hard parts. Anything that sends out a signal asks you first."), this);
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
        {"❉", "See nearby WiFi",    "Find the networks and devices around you.", "See nearby WiFi"},
        {"⬤", "Record traffic",     "Save WiFi data to a file for later.",       "Record traffic"},
        {"⌁", "Fake network",       "Run a safe practice WiFi network.",         "Fake network"},
        {"⚡", "Attacks (advanced)", "Send test signals. You arm this first.",    "Attacks (advanced)"},
        {"◉", "Radio setup",        "Change mode, channel, and power.",          "Radio setup"},
        {"▦", "My adapters",        "See your two WiFi sticks and name them.",   "My adapters"},
        {"☰", "History",            "Look back at everything you did.",          "History"},
        {"◈", "The hand",           "Live readings from the deck.",              "The hand"},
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
        m_adapterSummary->setText(QStringLiteral("<span style='color:#8E8E93;'>No WiFi sticks plugged in yet.</span>"));
        m_hint->setText(QStringLiteral("Plug in a WiFi stick. It shows up here in a few seconds, then pick a task."));
    } else {
        m_adapterSummary->setText(present.join(QStringLiteral("&nbsp;&nbsp;&nbsp;·&nbsp;&nbsp;&nbsp;")));
        m_hint->setText(QStringLiteral("Everything that only listens is one click. Anything that sends a signal asks you to confirm first."));
    }
}

}
