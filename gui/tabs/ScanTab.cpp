#include "gui/tabs/Tabs.h"
#include "gui/AppContext.h"
#include "gui/Theme.h"
#include "gui/widgets/Cards.h"
#include "gui/widgets/Charts.h"
#include "gui/widgets/Controls.h"
#include "gui/models/Models.h"

#include "core/Adapter.h"
#include "core/HelperClient.h"
#include "core/Iw.h"

#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QSortFilterProxyModel>
#include <QSplitter>
#include <QTableView>
#include <QVBoxLayout>

#include <algorithm>

namespace wl {

namespace {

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

StatCard *stat(const QString &caption, QWidget *parent)
{
    auto *s = new StatCard(parent);
    s->setCaption(caption);
    s->setValue(QStringLiteral("—"));
    return s;
}

}

ScanTab::ScanTab(AppContext *ctx, QWidget *parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 22);
    root->setSpacing(16);

    auto *head = new QHBoxLayout();
    auto *titles = new QVBoxLayout();
    titles->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("See nearby WiFi"), this);
    title->setFont(theme::uiFont(22, QFont::DemiBold, true));
    title->setStyleSheet(QStringLiteral("color:#F5F6F8;"));
    auto *sub = new QLabel(QStringLiteral("Press Start to list the WiFi networks around you. This only listens — it sends nothing out."), this);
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
    m_modeSel = new SegmentedControl(this);
    m_modeSel->setOptions({QStringLiteral("Faster"), QStringLiteral("Quieter")});
    m_modeSel->setToolTip(QStringLiteral("Faster also pokes networks so hidden ones show up. Quieter only listens."));
    head->addWidget(m_modeSel, 0, Qt::AlignVCenter);
    head->addSpacing(8);
    m_startBtn = new QPushButton(QStringLiteral("Start"), this);
    m_startBtn->setProperty("accent", true);
    m_startBtn->setCursor(Qt::PointingHandCursor);
    head->addWidget(m_startBtn, 0, Qt::AlignVCenter);
    auto *exportBtn = new QPushButton(QStringLiteral("Save to file"), this);
    exportBtn->setProperty("ghost", true);
    exportBtn->setCursor(Qt::PointingHandCursor);
    head->addWidget(exportBtn, 0, Qt::AlignVCenter);
    root->addLayout(head);

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(QStringLiteral("Search by name, channel, or lock type…"));
    m_filter->setClearButtonEnabled(true);
    root->addWidget(m_filter);

    m_banner = new BannerBar(this);
    root->addWidget(m_banner);

    auto *statsRow = new QHBoxLayout();
    statsRow->setSpacing(16);
    m_apCount = stat(QStringLiteral("Networks found"), this);
    m_strongest = stat(QStringLiteral("Strongest signal"), this);
    m_strongest->setUnit(QStringLiteral("dBm"));
    m_openCount = stat(QStringLiteral("No password"), this);
    m_topChannel = stat(QStringLiteral("Busiest channel"), this);
    statsRow->addWidget(m_apCount);
    statsRow->addWidget(m_strongest);
    statsRow->addWidget(m_openCount);
    statsRow->addWidget(m_topChannel);
    root->addLayout(statsRow);

    QVBoxLayout *barsBody = nullptr;
    Card *barsCard = section(QStringLiteral("Networks on each channel"), this, &barsBody);
    m_perChannel = new BarSeries(barsCard);
    m_perChannel->setUnit(QStringLiteral("networks"));
    barsBody->addWidget(m_perChannel);
    root->addWidget(barsCard);

    auto *split = new QSplitter(Qt::Horizontal, this);
    split->setChildrenCollapsible(false);

    m_model = new ApModel(this);
    m_proxy = new QSortFilterProxyModel(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->setFilterKeyColumn(-1);
    m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);

    m_table = new QTableView(split);
    m_table->setModel(m_proxy);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setSortingEnabled(true);
    m_table->setAlternatingRowColors(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    split->addWidget(m_table);

    QVBoxLayout *detailBody = nullptr;
    Card *detailCard = section(QStringLiteral("Details"), split, &detailBody);
    m_detail = new QLabel(QStringLiteral("Select an access point."), detailCard);
    m_detail->setFont(theme::uiFont(13));
    m_detail->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
    m_detail->setTextFormat(Qt::RichText);
    m_detail->setWordWrap(true);
    m_detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
    detailBody->addWidget(m_detail);
    detailBody->addWidget(new QLabel(QStringLiteral("SIGNAL"), detailCard));
    m_detailSpark = new Sparkline(detailCard);
    detailBody->addWidget(m_detailSpark);
    detailBody->addStretch(1);
    split->addWidget(detailCard);

    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 1);
    root->addWidget(split, 1);

    connect(m_startBtn, &QPushButton::clicked, this, &ScanTab::startScan);
    connect(exportBtn, &QPushButton::clicked, this, &ScanTab::exportCsv);
    connect(m_filter, &QLineEdit::textChanged, this, [this](const QString &t) {
        m_proxy->setFilterFixedString(t);
    });
    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged, this,
            [this](const QModelIndex &cur, const QModelIndex &) {
                if (cur.isValid())
                    showDetail(m_proxy->mapToSource(cur).row());
            });

    if (m_ctx->events)
        connect(m_ctx->events, &AppEvents::adaptersChanged, this, &ScanTab::onAdaptersChanged);
    if (m_ctx->helper)
        connect(m_ctx->helper, &HelperClient::finished, this,
                [this](const QString &action, const QJsonObject &reply) {
                    if (action == QLatin1String("scan.run"))
                        onScanFinished(reply);
                });

    onAdaptersChanged();
}

const Adapter *ScanTab::current() const
{
    const int i = m_adapterSel->currentIndex();
    if (i < 0 || i >= m_adapterIds.size())
        return nullptr;
    return m_ctx->adapterById(m_adapterIds.at(i));
}

void ScanTab::onAdaptersChanged()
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
    m_startBtn->setEnabled(have && !m_scanning);

    if (!have)
        m_banner->show(BannerBar::Level::Info,
                       QStringLiteral("No WiFi stick plugged in — plug one in, then press Start."));
}

void ScanTab::startScan()
{
    if (!m_ctx->helper || m_scanning)
        return;

    QVector<const Adapter *> targets;
    if (m_ctx->adapterMode == AdapterMode::Both) {
        for (const Adapter &a : m_ctx->adapters) {
            if (a.present && a.id != QLatin1String("?"))
                targets << &a;
        }
    } else if (const Adapter *a = current()) {
        targets << a;
    }
    if (targets.isEmpty())
        return;

    m_scanning = true;
    m_startBtn->setEnabled(false);
    m_startBtn->setText(QStringLiteral("Scanning…"));
    m_accum.clear();
    m_pendingScans = targets.size();

    const bool passive = m_modeSel->currentIndex() == 1;
    m_banner->show(BannerBar::Level::Info,
                   targets.size() > 1
                       ? QStringLiteral("Looking for WiFi on both adapters — approve the password box if it pops up.")
                       : QStringLiteral("Looking for WiFi on adapter %1 — approve the password box if it pops up. Takes a few seconds.")
                             .arg(targets.first()->id));

    for (const Adapter *a : targets) {
        QJsonObject p;
        p[QStringLiteral("usb_path")] = a->usbPath;
        p[QStringLiteral("perm_mac")] = a->permMac;
        p[QStringLiteral("passive")] = passive;
        m_ctx->helper->call(QStringLiteral("scan.run"), p);
        m_ctx->auditUi(QStringLiteral("scan.run"), a->id,
                       passive ? QStringLiteral("passive") : QStringLiteral("active"),
                       QStringLiteral("R"), QStringLiteral("sent"));
    }
}

void ScanTab::onScanFinished(const QJsonObject &reply)
{
    if (!m_scanning)
        return;
    if (m_pendingScans > 0)
        --m_pendingScans;

    if (reply.value(QStringLiteral("ok")).toBool()) {
        const QVector<ScanResult> part = Iw::parseScan(reply.value(QStringLiteral("stdout")).toString());
        for (const ScanResult &r : part) {
            int found = -1;
            for (int i = 0; i < m_accum.size(); ++i) {
                if (m_accum[i].bssid.compare(r.bssid, Qt::CaseInsensitive) == 0) {
                    found = i;
                    break;
                }
            }
            if (found < 0)
                m_accum << r;
            else if (r.signalDbm > m_accum[found].signalDbm)
                m_accum[found] = r;
        }
    }

    if (m_pendingScans > 0)
        return;

    m_scanning = false;
    m_startBtn->setText(QStringLiteral("Start"));
    m_startBtn->setEnabled(current() != nullptr);

    m_results = m_accum;
    m_model->setResults(m_results);
    rebuildStats();
    m_table->sortByColumn(3, Qt::DescendingOrder);
    if (m_results.isEmpty())
        m_banner->show(BannerBar::Level::Warning,
                       QStringLiteral("No WiFi networks found nearby."));
    else
        m_banner->show(BannerBar::Level::Success,
                       QStringLiteral("Found %1 network%2 nearby.")
                           .arg(m_results.size()).arg(m_results.size() == 1 ? QString() : QStringLiteral("s")));
}

void ScanTab::rebuildStats()
{
    const int n = m_results.size();
    m_apCount->setValue(QString::number(n));

    int strongest = -127;
    int openCount = 0;
    QVector<int> perCh(15, 0);
    for (const ScanResult &r : m_results) {
        if (r.signalDbm > strongest)
            strongest = r.signalDbm;
        const QString sec = r.security.toLower();
        if (sec.isEmpty() || sec == QLatin1String("open"))
            ++openCount;
        if (r.channel >= 1 && r.channel <= 14)
            ++perCh[r.channel];
    }

    m_strongest->setValue(n ? QString::number(strongest) : QStringLiteral("—"));
    m_openCount->setValue(QString::number(openCount));

    int topCh = 0;
    int topN = 0;
    for (int c = 1; c <= 14; ++c) {
        if (perCh[c] > topN) { topN = perCh[c]; topCh = c; }
    }
    m_topChannel->setValue(topCh ? QString::number(topCh) : QStringLiteral("—"));

    QVector<int> bars;
    QStringList labels;
    for (int c = 1; c <= 14; ++c) {
        bars << perCh[c];
        labels << QString::number(c);
    }
    m_perChannel->setBars(bars, labels);
    m_perChannel->setHighlight(topCh > 0 ? topCh - 1 : -1);
}

void ScanTab::showDetail(int row)
{
    if (row < 0 || row >= m_results.size())
        return;
    const ScanResult &r = m_results.at(row);
    const QString ssid = r.ssid.isEmpty() ? QStringLiteral("&lt;hidden&gt;") : r.ssid.toHtmlEscaped();
    m_detail->setText(
        QStringLiteral("<div style='color:#F5F6F8;font-size:15px;'><b>%1</b></div>"
                       "<div style='color:#6E7681;font-family:monospace;margin-top:6px;'>%2</div>"
                       "<div style='color:#A3AAB5;margin-top:10px;line-height:150%;'>"
                       "Channel %3 · %4 MHz<br>%5<br>%6</div>")
            .arg(ssid, r.bssid, QString::number(r.channel), QString::number(r.frequencyMhz),
                 r.width, r.security));

    QVector<double> data;
    for (int i = 0; i < 24; ++i)
        data << r.signalDbm;
    m_detailSpark->setColour(r.signalDbm >= -60 ? theme::success()
                             : r.signalDbm >= -70 ? theme::warning() : theme::danger());
    m_detailSpark->setData(data);
}

void ScanTab::exportCsv()
{
    if (m_results.isEmpty()) {
        m_banner->show(BannerBar::Level::Warning, QStringLiteral("Nothing to export — run a scan first."));
        return;
    }
    const QString suggested = QDir(m_ctx->capturesDir()).filePath(
        QStringLiteral("csv/scan-%1.csv").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"))));
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export scan to CSV"),
                                                      suggested, QStringLiteral("CSV (*.csv)"));
    if (path.isEmpty())
        return;

    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        m_banner->show(BannerBar::Level::Error, QStringLiteral("Could not write %1").arg(path));
        return;
    }
    QByteArray out = "ssid,bssid,channel,frequency_mhz,signal_dbm,security,width\r\n";
    auto esc = [](QString v) {
        v.replace(QLatin1Char('"'), QLatin1String("\"\""));
        return QStringLiteral("\"%1\"").arg(v);
    };
    for (const ScanResult &r : m_results) {
        out += QStringLiteral("%1,%2,%3,%4,%5,%6,%7\r\n")
                   .arg(esc(r.ssid), esc(r.bssid), QString::number(r.channel),
                        QString::number(r.frequencyMhz), QString::number(r.signalDbm),
                        esc(r.security), esc(r.width)).toUtf8();
    }
    f.write(out);
    if (f.commit()) {
        m_banner->show(BannerBar::Level::Success, QStringLiteral("Exported %1 rows to %2").arg(m_results.size()).arg(path));
        m_ctx->auditUi(QStringLiteral("scan.export"), current() ? current()->id : QString(),
                       path, QStringLiteral("P"), QStringLiteral("ok"));
    } else {
        m_banner->show(BannerBar::Level::Error, QStringLiteral("Could not save %1").arg(path));
    }
}

}
