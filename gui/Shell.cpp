#include "gui/Shell.h"
#include "gui/AppContext.h"
#include "gui/widgets/Controls.h"
#include "gui/tabs/Tabs.h"

#include <QHBoxLayout>
#include <QStackedWidget>

namespace wl {

Shell::Shell(AppContext *ctx, QWidget *parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    auto *h = new QHBoxLayout(this);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);

    m_rail = new NavRail(this);
    m_stack = new QStackedWidget(this);
    m_stack->setContentsMargins(0, 0, 0, 0);

    struct Entry { const char *glyph; const char *label; QWidget *page; };
    const QVector<Entry> entries = {
        {"⌂", "Home",         new HomeTab(ctx)},
        {"▦", "Adapters",     new AdaptersTab(ctx)},
        {"◉", "Radio",        new RadioTab(ctx)},
        {"❉", "Scan",         new ScanTab(ctx)},
        {"⬤", "Capture",      new CaptureTab(ctx)},
        {"⚡", "Inject",       new InjectTab(ctx)},
        {"⌁", "Access point", new ApTab(ctx)},
        {"☰", "Audit",        new AuditTab(ctx)},
        {"◈", "Deck",         new DeckTab(ctx)},
    };

    for (const Entry &e : entries) {
        m_rail->addItem(QString::fromUtf8(e.glyph), QString::fromUtf8(e.label));
        m_stack->addWidget(e.page);
        m_titles << QString::fromUtf8(e.label);
    }

    h->addWidget(m_rail);
    h->addWidget(m_stack, 1);

    connect(m_rail, &NavRail::currentChanged, this, [this](int i) {
        m_stack->setCurrentIndex(i);
        emit pageChanged(m_titles.value(i));
    });

    if (ctx->events)
        connect(ctx->events, &AppEvents::navigateRequested, this, [this](const QString &title) {
            const int i = m_titles.indexOf(title);
            if (i < 0)
                return;
            m_rail->setCurrentIndex(i);
            m_stack->setCurrentIndex(i);
            emit pageChanged(title);
        });

    m_rail->setCurrentIndex(0);
    m_stack->setCurrentIndex(0);
}

QString Shell::currentTitle() const
{
    return m_titles.value(m_stack->currentIndex());
}

void Shell::selectIndex(int index)
{
    if (index < 0 || index >= m_titles.size())
        return;
    m_rail->setCurrentIndex(index);
    m_stack->setCurrentIndex(index);
    emit pageChanged(m_titles.value(index));
}

}
