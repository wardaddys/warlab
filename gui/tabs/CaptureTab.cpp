#include "gui/tabs/Tabs.h"
#include "gui/AppContext.h"
#include "gui/Theme.h"
#include "gui/widgets/Cards.h"
#include "gui/widgets/Charts.h"
#include "gui/widgets/Controls.h"

#include "core/Adapter.h"
#include "core/HelperClient.h"

#include <QClipboard>
#include <QComboBox>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace wl {

namespace {

constexpr double kAvgFrameBytes = 256.0;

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

QString humanBytes(qint64 b)
{
    if (b < 1024)
        return QStringLiteral("%1 B").arg(b);
    if (b < 1024 * 1024)
        return QStringLiteral("%1 KB").arg(b / 1024.0, 0, 'f', 1);
    return QStringLiteral("%1 MB").arg(b / (1024.0 * 1024.0), 0, 'f', 2);
}

}

CaptureTab::CaptureTab(AppContext *ctx, QWidget *parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 22);
    root->setSpacing(16);

    auto *head = new QHBoxLayout();
    auto *titles = new QVBoxLayout();
    titles->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("Record traffic"), this);
    title->setFont(theme::uiFont(22, QFont::DemiBold, true));
    title->setStyleSheet(QStringLiteral("color:#F5F6F8;"));
    auto *sub = new QLabel(QStringLiteral("Choose what to record and which channel, then press REC to save it to a file."), this);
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

    m_mode = new QComboBox(this);
    m_mode->addItem(QStringLiteral("Networks & handshakes"), QStringLiteral("airodump"));
    m_mode->addItem(QStringLiteral("Everything (raw)"), QStringLiteral("raw"));
    m_mode->addItem(QStringLiteral("Fast WPA2 key (PMKID)"), QStringLiteral("pmkid"));
    m_mode->setToolTip(QStringLiteral("airodump: AP/client CSV + pcap · raw: tshark/tcpdump pcap · "
                                      "pmkid: hcxdumptool (transmits — risk T)"));
    head->addWidget(m_mode, 0, Qt::AlignVCenter);
    head->addSpacing(8);

    m_channel = new QComboBox(this);
    for (int c = 1; c <= 14; ++c)
        m_channel->addItem(QStringLiteral("ch %1").arg(c), c);
    m_channel->setCurrentIndex(5);
    head->addWidget(m_channel, 0, Qt::AlignVCenter);
    head->addSpacing(8);

    m_recBtn = new QPushButton(QStringLiteral("● REC"), this);
    m_recBtn->setProperty("accent", true);
    m_recBtn->setCursor(Qt::PointingHandCursor);
    head->addWidget(m_recBtn, 0, Qt::AlignVCenter);
    root->addLayout(head);

    auto *statusRow = new QHBoxLayout();
    m_pathLabel = new QLabel(QStringLiteral("Nothing recorded yet."), this);
    m_pathLabel->setFont(theme::monoFont(12));
    m_pathLabel->setStyleSheet(QStringLiteral("color:#6E7681;"));
    m_pathLabel->setTextFormat(Qt::RichText);
    m_pathLabel->setOpenExternalLinks(false);
    m_pathLabel->setToolTip(QStringLiteral("Click the path to copy it"));
    statusRow->addWidget(m_pathLabel, 1);
    m_statLabel = new QLabel(QString(), this);
    m_statLabel->setFont(theme::uiFont(12, QFont::DemiBold));
    m_statLabel->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
    statusRow->addWidget(m_statLabel, 0, Qt::AlignRight);
    root->addLayout(statusRow);

    m_banner = new BannerBar(this);
    root->addWidget(m_banner);

    QVBoxLayout *chartBody = nullptr;
    Card *chartCard = section(QStringLiteral("Activity (packets per second)"), this, &chartBody);
    m_pps = new LiveChart(chartCard);
    m_pps->setUnit(QStringLiteral("pps"));
    m_pps->setColour(theme::accent());
    chartBody->addWidget(m_pps);
    root->addWidget(chartCard, 1);

    auto *statsRow = new QHBoxLayout();
    statsRow->setSpacing(16);
    m_ppsCard = new StatCard(this);
    m_ppsCard->setCaption(QStringLiteral("pps (est.)"));
    m_ppsCard->setValue(QStringLiteral("0"));
    m_sizeCard = new StatCard(this);
    m_sizeCard->setCaption(QStringLiteral("Captured"));
    m_sizeCard->setValue(QStringLiteral("0 B"));
    m_elapsedCard = new StatCard(this);
    m_elapsedCard->setCaption(QStringLiteral("Elapsed"));
    m_elapsedCard->setValue(QStringLiteral("0 s"));
    statsRow->addWidget(m_ppsCard);
    statsRow->addWidget(m_sizeCard);
    statsRow->addWidget(m_elapsedCard);
    root->addLayout(statsRow);

    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(1000);

    connect(m_recBtn, &QPushButton::clicked, this, &CaptureTab::toggleRecord);
    connect(m_pollTimer, &QTimer::timeout, this, &CaptureTab::poll);
    connect(m_pathLabel, &QLabel::linkActivated, this, [this] {
        if (!m_outPath.isEmpty()) {
            QGuiApplication::clipboard()->setText(m_outPath);
            m_banner->show(BannerBar::Level::Info, QStringLiteral("Copied the file location."));
        }
    });
    connect(m_mode, &QComboBox::currentIndexChanged, this, [this] {
        if (!m_recording) {
            if (m_mode->currentData().toString() == QLatin1String("pmkid"))
                m_banner->show(BannerBar::Level::Warning,
                               QStringLiteral("This sends a few packets to the network to grab its key fast. "
                                              "Only inside the shielded room, on your own network."));
            else
                m_banner->dismiss();
        }
    });

    if (m_ctx->events)
        connect(m_ctx->events, &AppEvents::adaptersChanged, this, &CaptureTab::onAdaptersChanged);
    if (m_ctx->helper)
        connect(m_ctx->helper, &HelperClient::finished, this, &CaptureTab::onReply);

    onAdaptersChanged();
}

static QString pathAnchor(const QString &path)
{
    return QStringLiteral("<a href='copy' style='color:#A3AAB5;text-decoration:none;'>%1</a>")
        .arg(path.toHtmlEscaped());
}

const Adapter *CaptureTab::current() const
{
    const int i = m_adapterSel->currentIndex();
    if (i < 0 || i >= m_adapterIds.size())
        return nullptr;
    return m_ctx->adapterById(m_adapterIds.at(i));
}

void CaptureTab::onAdaptersChanged()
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
    m_recBtn->setEnabled(have || m_recording);
    m_adapterSel->setEnabled(!m_recording);
    m_mode->setEnabled(!m_recording);
    m_channel->setEnabled(!m_recording);
    if (!have && !m_recording)
        m_banner->show(BannerBar::Level::Info, QStringLiteral("No WiFi stick plugged in — plug one in to record."));
}

void CaptureTab::toggleRecord()
{
    if (!m_ctx->helper)
        return;

    if (m_recording) {
        const Adapter *a = current();
        if (!a) {
            m_banner->show(BannerBar::Level::Error,
                           QStringLiteral("The capturing adapter is no longer present — cannot send a clean stop."));
            return;
        }
        QJsonObject p;
        p[QStringLiteral("usb_path")] = a->usbPath;
        m_ctx->helper->call(QStringLiteral("capture.stop"), p);
        m_ctx->auditUi(QStringLiteral("capture.stop"), a ? a->id : QString(), m_outPath,
                       QStringLiteral("R"), QStringLiteral("sent"));
        m_recBtn->setEnabled(false);
        m_recBtn->setText(QStringLiteral("Stopping…"));
        return;
    }

    const Adapter *a = current();
    if (!a)
        return;
    const QString mode = m_mode->currentData().toString();
    const int channel = m_channel->currentData().toInt();

    QJsonObject p;
    p[QStringLiteral("usb_path")] = a->usbPath;
    p[QStringLiteral("perm_mac")] = a->permMac;
    p[QStringLiteral("mode")] = mode;
    p[QStringLiteral("channel")] = QString::number(channel);
    m_ctx->helper->call(QStringLiteral("capture.start"), p);
    m_ctx->auditUi(QStringLiteral("capture.start"), a->id,
                   QStringLiteral("%1 ch %2").arg(mode).arg(channel),
                   mode == QLatin1String("pmkid") ? QStringLiteral("T") : QStringLiteral("R"),
                   QStringLiteral("sent"));
    m_recBtn->setEnabled(false);
    m_recBtn->setText(QStringLiteral("Starting…"));
    m_banner->show(BannerBar::Level::Info,
                   QStringLiteral("Starting %1 capture on %2 ch %3 — authenticate if prompted.")
                       .arg(mode, a->id).arg(channel));
}

void CaptureTab::poll()
{
    const Adapter *a = current();
    if (!m_recording || !a || !m_ctx->helper)
        return;
    ++m_elapsed;
    m_elapsedCard->setValue(QStringLiteral("%1 s").arg(m_elapsed));
    if (m_ctx->helper->busy())
        return;
    QJsonObject p;
    p[QStringLiteral("usb_path")] = a->usbPath;
    m_ctx->helper->call(QStringLiteral("capture.status"), p);
}

void CaptureTab::onReply(const QString &action, const QJsonObject &reply)
{
    const bool ok = reply.value(QStringLiteral("ok")).toBool();
    const QJsonObject data = reply.value(QStringLiteral("data")).toObject();

    if (action == QLatin1String("capture.start")) {
        if (!ok) {
            m_recBtn->setEnabled(true);
            m_recBtn->setText(QStringLiteral("● REC"));
            m_banner->show(BannerBar::Level::Error,
                           QStringLiteral("Could not start capture: %1")
                               .arg(reply.value(QStringLiteral("error")).toString(QStringLiteral("unknown error"))));
            return;
        }
        m_recording = true;
        m_outPath = data.value(QStringLiteral("path")).toString();
        m_lastBytes = 0;
        m_elapsed = 0;
        m_pps->clear();
        m_ppsCard->setValue(QStringLiteral("0"));
        m_sizeCard->setValue(QStringLiteral("0 B"));
        m_elapsedCard->setValue(QStringLiteral("0 s"));
        m_pathLabel->setText(m_outPath.isEmpty() ? QStringLiteral("(capture running)") : pathAnchor(m_outPath));
        m_pathLabel->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
        m_recBtn->setEnabled(true);
        m_recBtn->setProperty("accent", false);
        m_recBtn->setProperty("danger", true);
        m_recBtn->setText(QStringLiteral("■ Stop"));
        m_recBtn->style()->unpolish(m_recBtn);
        m_recBtn->style()->polish(m_recBtn);
        m_banner->show(BannerBar::Level::Success, QStringLiteral("Recording. Press Stop when you're done."));
        m_pollTimer->start();
        onAdaptersChanged();
        return;
    }

    if (action == QLatin1String("capture.stop")) {
        m_pollTimer->stop();
        m_recording = false;
        m_recBtn->setEnabled(current() != nullptr);
        m_recBtn->setProperty("danger", false);
        m_recBtn->setProperty("accent", true);
        m_recBtn->setText(QStringLiteral("● REC"));
        m_recBtn->style()->unpolish(m_recBtn);
        m_recBtn->style()->polish(m_recBtn);
        m_statLabel->setText(QString());
        m_banner->show(BannerBar::Level::Info,
                       m_outPath.isEmpty() ? QStringLiteral("Capture stopped.")
                                           : QStringLiteral("Capture stopped. Saved to %1").arg(m_outPath));
        onAdaptersChanged();
        return;
    }

    if (action == QLatin1String("capture.status")) {
        if (!ok)
            return;
        const bool running = data.value(QStringLiteral("running")).toBool();
        const qint64 bytes = static_cast<qint64>(data.value(QStringLiteral("bytes")).toDouble());
        const QString path = data.value(QStringLiteral("path")).toString();

        if (!running && m_recording) {

            m_pollTimer->stop();
            m_recording = false;
            m_recBtn->setProperty("danger", false);
            m_recBtn->setProperty("accent", true);
            m_recBtn->setText(QStringLiteral("● REC"));
            m_recBtn->style()->unpolish(m_recBtn);
            m_recBtn->style()->polish(m_recBtn);
            m_recBtn->setEnabled(current() != nullptr);
            m_banner->show(BannerBar::Level::Warning,
                           QStringLiteral("The capture process stopped unexpectedly. Check the tool is installed."));
            onAdaptersChanged();
            return;
        }

        const qint64 delta = m_lastBytes > 0 ? std::max<qint64>(0, bytes - m_lastBytes) : 0;
        m_lastBytes = bytes;
        const int ppsEst = static_cast<int>(delta / kAvgFrameBytes);
        m_pps->push(ppsEst);
        m_ppsCard->setValue(QString::number(ppsEst));
        m_sizeCard->setValue(humanBytes(bytes));
        if (!path.isEmpty() && path != m_outPath) {
            m_outPath = path;
            m_pathLabel->setText(pathAnchor(path));
        }
        m_statLabel->setText(QStringLiteral("● %1 · %2").arg(humanBytes(bytes)).arg(QStringLiteral("%1 pps").arg(ppsEst)));
        return;
    }
}

}
