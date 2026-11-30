#include "gui/tabs/Tabs.h"

#include "gui/AppContext.h"
#include "gui/DeckBridge.h"
#include "gui/Theme.h"

#include "core/DeckTelemetry.h"

#include <QLabel>
#include <QPlainTextEdit>
#include <QVBoxLayout>

namespace wl {

DeckTab::DeckTab(AppContext *ctx, QWidget *parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(10);

    auto *title = new QLabel(QStringLiteral("Deck"), this);
    title->setFont(theme::uiFont(22, QFont::DemiBold, true));
    root->addWidget(title);

    m_status = new QLabel(this);
    m_status->setFont(theme::uiFont(15, QFont::DemiBold));
    root->addWidget(m_status);

    m_sub = new QLabel(
        QStringLiteral("Read-only telemetry over USB-CDC. BLE, nRF24 and attack-verification "
                       "frames from the hand land here. The deck transmits only inside the "
                       "shielded room, under its own arm gate."),
        this);
    m_sub->setProperty("role", "muted");
    m_sub->setWordWrap(true);
    root->addWidget(m_sub);

    auto *logLabel = new QLabel(QStringLiteral("TELEMETRY"), this);
    logLabel->setProperty("role", "label");
    root->addWidget(logLabel);

    m_log = new QPlainTextEdit(this);
    m_log->setReadOnly(true);
    m_log->setFont(theme::monoFont(12));
    m_log->setStyleSheet(QStringLiteral(
        "background:#0D0F13; border:1px solid rgba(255,255,255,0.06); border-radius:10px;"));
    m_log->setPlaceholderText(
        QStringLiteral("LXVEOS frames appear here when the deck is attached on its USB port."));
    root->addWidget(m_log, 1);

    setLink(m_ctx->deck && m_ctx->deck->connected());

    if (m_ctx->deck) {
        connect(m_ctx->deck, &DeckBridge::linkChanged, this, [this](bool up) { setLink(up); });
        connect(m_ctx->deck, &DeckBridge::frame, this, [this](const DeckFrame &f) { onFrame(f); });
    }
}

void DeckTab::setLink(bool up)
{
    m_status->setText(up ? QStringLiteral("● Deck connected")
                         : QStringLiteral("○ No deck attached"));
    m_status->setStyleSheet(up ? QStringLiteral("color:#34D399;")
                               : QStringLiteral("color:#6E7681;"));
}

void DeckTab::onFrame(const DeckFrame &frame)
{
    QStringList parts;
    for (auto it = frame.fields.constBegin(); it != frame.fields.constEnd(); ++it)
        parts << QStringLiteral("%1=%2").arg(it.key(), it.value());
    m_log->appendPlainText(QStringLiteral("%1  %2").arg(frame.type, parts.join(QLatin1Char(' '))));
}

}
