#include "gui/tabs/Tabs.h"
#include "gui/AppContext.h"
#include "gui/Theme.h"
#include "gui/widgets/Cards.h"
#include "gui/widgets/Controls.h"
#include "gui/models/Models.h"

#include "core/Audit.h"
#include "core/HelperClient.h"
#include "core/Scope.h"

#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QSortFilterProxyModel>
#include <QTableView>
#include <QVBoxLayout>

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

}

AuditTab::AuditTab(AppContext *ctx, QWidget *parent)
    : QWidget(parent)
    , m_ctx(ctx)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 22);
    root->setSpacing(16);

    auto *head = new QHBoxLayout();
    auto *titles = new QVBoxLayout();
    titles->setSpacing(2);
    auto *title = new QLabel(QStringLiteral("History"), this);
    title->setFont(theme::uiFont(22, QFont::DemiBold, true));
    title->setStyleSheet(QStringLiteral("color:#F5F6F8;"));
    auto *sub = new QLabel(QStringLiteral("Everything you've done, plus the list of gear you're allowed to test."), this);
    sub->setFont(theme::uiFont(13));
    sub->setStyleSheet(QStringLiteral("color:#A3AAB5;"));
    titles->addWidget(title);
    titles->addWidget(sub);
    head->addLayout(titles);
    head->addStretch(1);
    m_sourceSel = new SegmentedControl(this);
    m_sourceSel->setOptions({QStringLiteral("ui-audit"), QStringLiteral("privileged")});
    head->addWidget(m_sourceSel, 0, Qt::AlignVCenter);
    head->addSpacing(8);
    auto *exportBtn = new QPushButton(QStringLiteral("Export session"), this);
    exportBtn->setProperty("ghost", true);
    exportBtn->setCursor(Qt::PointingHandCursor);
    head->addWidget(exportBtn, 0, Qt::AlignVCenter);
    root->addLayout(head);

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(QStringLiteral("Filter by action, risk, result…"));
    m_filter->setClearButtonEnabled(true);
    root->addWidget(m_filter);

    m_banner = new BannerBar(this);
    root->addWidget(m_banner);

    QVBoxLayout *tlBody = nullptr;
    Card *tlCard = section(QStringLiteral("Timeline"), this, &tlBody);
    m_model = new LogModel(this);
    m_proxy = new QSortFilterProxyModel(this);
    m_proxy->setSourceModel(m_model);
    m_proxy->setFilterKeyColumn(-1);
    m_proxy->setFilterCaseSensitivity(Qt::CaseInsensitive);
    m_table = new QTableView(tlCard);
    m_table->setModel(m_proxy);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    tlBody->addWidget(m_table);
    root->addWidget(tlCard, 2);

    QVBoxLayout *scBody = nullptr;
    Card *scCard = section(QStringLiteral("Scope"), this, &scBody);
    m_scopeModel = new ScopeModel(this);
    m_scopeTable = new QTableView(scCard);
    m_scopeTable->setModel(m_scopeModel);
    m_scopeTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_scopeTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_scopeTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_scopeTable->verticalHeader()->setVisible(false);
    m_scopeTable->horizontalHeader()->setStretchLastSection(true);
    m_scopeTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_scopeTable->setMaximumHeight(160);
    scBody->addWidget(m_scopeTable);

    auto *addRow = new QHBoxLayout();
    m_scopeLabel = new QLineEdit(scCard);
    m_scopeLabel->setPlaceholderText(QStringLiteral("label"));
    m_scopeBssid = new QLineEdit(scCard);
    m_scopeBssid->setPlaceholderText(QStringLiteral("aa:bb:cc:dd:ee:ff"));
    m_scopeBssid->setFont(theme::monoFont(12));
    m_scopeNotes = new QLineEdit(scCard);
    m_scopeNotes->setPlaceholderText(QStringLiteral("notes"));
    auto *addBtn = new QPushButton(QStringLiteral("Add"), scCard);
    addBtn->setProperty("accent", true);
    addBtn->setCursor(Qt::PointingHandCursor);
    auto *removeBtn = new QPushButton(QStringLiteral("Remove"), scCard);
    removeBtn->setProperty("ghost", true);
    removeBtn->setCursor(Qt::PointingHandCursor);
    auto *saveBtn = new QPushButton(QStringLiteral("Save + install"), scCard);
    saveBtn->setProperty("accent", true);
    saveBtn->setCursor(Qt::PointingHandCursor);
    addRow->addWidget(m_scopeLabel, 1);
    addRow->addWidget(m_scopeBssid, 1);
    addRow->addWidget(m_scopeNotes, 1);
    addRow->addWidget(addBtn);
    addRow->addWidget(removeBtn);
    addRow->addStretch(1);
    addRow->addWidget(saveBtn);
    scBody->addLayout(addRow);
    root->addWidget(scCard, 1);

    connect(m_sourceSel, &SegmentedControl::currentChanged, this, [this] { reload(); });
    connect(m_filter, &QLineEdit::textChanged, this, [this](const QString &t) {
        m_proxy->setFilterFixedString(t);
    });
    connect(exportBtn, &QPushButton::clicked, this, &AuditTab::exportSession);
    connect(addBtn, &QPushButton::clicked, this, &AuditTab::addScopeEntry);
    connect(removeBtn, &QPushButton::clicked, this, &AuditTab::removeScopeEntry);
    connect(saveBtn, &QPushButton::clicked, this, &AuditTab::saveScope);

    if (m_ctx->helper)
        connect(m_ctx->helper, &HelperClient::finished, this,
                [this](const QString &action, const QJsonObject &reply) {
                    if (action == QLatin1String("audit.tail")) {
                        if (!reply.value(QStringLiteral("ok")).toBool()) {
                            m_banner->show(BannerBar::Level::Error,
                                           QStringLiteral("Could not read the privileged log: %1")
                                               .arg(reply.value(QStringLiteral("error")).toString()));
                            return;
                        }
                        QVector<AuditRecord> recs;
                        const QJsonArray arr = reply.value(QStringLiteral("data")).toObject()
                                                   .value(QStringLiteral("records")).toArray();
                        for (const QJsonValue &v : arr)
                            recs << AuditRecord::fromJson(v.toObject());
                        m_model->setRecords(recs);
                        m_banner->show(BannerBar::Level::Info,
                                       QStringLiteral("Loaded %1 privileged audit line%2.")
                                           .arg(recs.size()).arg(recs.size() == 1 ? QString() : QStringLiteral("s")));
                    } else if (action == QLatin1String("scope.install")) {
                        if (reply.value(QStringLiteral("ok")).toBool())
                            m_banner->show(BannerBar::Level::Success,
                                           QStringLiteral("Scope installed to the helper (%1 entries).")
                                               .arg(reply.value(QStringLiteral("data")).toObject()
                                                        .value(QStringLiteral("entries")).toInt()));
                        else
                            m_banner->show(BannerBar::Level::Error,
                                           QStringLiteral("Saved locally, but install failed: %1")
                                               .arg(reply.value(QStringLiteral("error")).toString()));
                    }
                });

    if (m_ctx->scope)
        m_scopeModel->setEntries(m_ctx->scope->entries);
    reload();
}

void AuditTab::reload()
{
    if (m_sourceSel->currentIndex() == 1) {
        loadPrivileged();
        return;
    }
    QVector<AuditRecord> recs;
    if (m_ctx->uiAudit)
        recs = m_ctx->uiAudit->tail(1000);
    m_model->setRecords(recs);
}

void AuditTab::loadPrivileged()
{
    if (!m_ctx->helper || !m_ctx->helper->available()) {
        m_banner->show(BannerBar::Level::Warning,
                       QStringLiteral("The helper is not available — cannot read the privileged log."));
        m_model->setRecords({});
        return;
    }
    QJsonObject p;
    p[QStringLiteral("lines")] = 1000;
    m_ctx->helper->call(QStringLiteral("audit.tail"), p);
}

void AuditTab::exportSession()
{
    const QString suggested = QDir(m_ctx->logsDir()).filePath(
        QStringLiteral("session-%1.md").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"))));
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Export session"),
                                                      suggested, QStringLiteral("Markdown (*.md)"));
    if (path.isEmpty())
        return;

    const QString src = m_sourceSel->currentIndex() == 1 ? QStringLiteral("privileged helper log")
                                                         : QStringLiteral("ui-audit log");
    QString md;
    md += QStringLiteral("# warlab session export\n\n");
    md += QStringLiteral("- Exported: %1\n").arg(QDateTime::currentDateTime().toString(Qt::ISODate));
    md += QStringLiteral("- Source: %1\n").arg(src);
    md += QStringLiteral("- Lines: %1\n\n").arg(m_model->rowCount());
    md += QStringLiteral("| Time | Actor | Action | Risk | Result |\n");
    md += QStringLiteral("|---|---|---|---|---|\n");
    for (int r = 0; r < m_model->rowCount(); ++r) {
        auto cell = [this, r](int c) { return m_model->data(m_model->index(r, c), Qt::DisplayRole).toString(); };
        md += QStringLiteral("| %1 | %2 | %3 | %4 | %5 |\n")
                  .arg(cell(0), cell(1), cell(2), cell(3), cell(4));
    }

    QDir().mkpath(QDir(m_ctx->logsDir()).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        m_banner->show(BannerBar::Level::Error, QStringLiteral("Could not write %1").arg(path));
        return;
    }
    f.write(md.toUtf8());
    if (f.commit()) {
        m_banner->show(BannerBar::Level::Success, QStringLiteral("Session exported to %1").arg(path));
        m_ctx->auditUi(QStringLiteral("audit.export"), QString(), path, QStringLiteral("P"), QStringLiteral("ok"));
    } else {
        m_banner->show(BannerBar::Level::Error, QStringLiteral("Could not save %1").arg(path));
    }
}

void AuditTab::addScopeEntry()
{
    const QString bssid = Scope::normaliseBssid(m_scopeBssid->text());
    if (!Scope::validBssid(bssid)) {
        m_banner->show(BannerBar::Level::Error, QStringLiteral("Enter a valid BSSID (aa:bb:cc:dd:ee:ff)."));
        return;
    }
    QVector<ScopeEntry> entries = m_scopeModel->entries();
    for (const ScopeEntry &e : entries) {
        if (Scope::normaliseBssid(e.bssid) == bssid) {
            m_banner->show(BannerBar::Level::Warning, QStringLiteral("%1 is already in scope.").arg(bssid));
            return;
        }
    }
    ScopeEntry e;
    e.label = m_scopeLabel->text().trimmed();
    e.bssid = bssid;
    e.notes = m_scopeNotes->text().trimmed();
    entries.append(e);
    m_scopeModel->setEntries(entries);
    m_scopeLabel->clear();
    m_scopeBssid->clear();
    m_scopeNotes->clear();
    m_banner->show(BannerBar::Level::Info, QStringLiteral("Added %1 — Save + install to apply.").arg(bssid));
}

void AuditTab::removeScopeEntry()
{
    const QModelIndex idx = m_scopeTable->currentIndex();
    if (!idx.isValid()) {
        m_banner->show(BannerBar::Level::Warning, QStringLiteral("Select a scope row to remove."));
        return;
    }
    QVector<ScopeEntry> entries = m_scopeModel->entries();
    if (idx.row() < 0 || idx.row() >= entries.size())
        return;
    const QString bssid = entries.at(idx.row()).bssid;
    entries.removeAt(idx.row());
    m_scopeModel->setEntries(entries);
    m_banner->show(BannerBar::Level::Info, QStringLiteral("Removed %1 — Save + install to apply.").arg(bssid));
}

void AuditTab::saveScope()
{
    Scope s;
    s.entries = m_scopeModel->entries();

    QString err;
    QDir().mkpath(QDir(m_ctx->configDir()).absolutePath());
    if (!s.save(m_ctx->scopePath(), &err)) {
        m_banner->show(BannerBar::Level::Error, QStringLiteral("Could not save scope: %1").arg(err));
        return;
    }

    if (m_ctx->scope)
        m_ctx->scope->entries = s.entries;
    m_ctx->auditUi(QStringLiteral("scope.save"), QString(), m_ctx->scopePath(),
                   QStringLiteral("P"), QStringLiteral("ok"),
                   QStringLiteral("%1 entries").arg(s.entries.size()));

    if (m_ctx->helper && m_ctx->helper->available() && !s.entries.isEmpty()) {
        QJsonObject p;
        p[QStringLiteral("path")] = m_ctx->scopePath();
        m_ctx->helper->call(QStringLiteral("scope.install"), p);
        m_banner->show(BannerBar::Level::Info, QStringLiteral("Saved locally; installing to the helper…"));
    } else {
        m_banner->show(BannerBar::Level::Success,
                       QStringLiteral("Saved %1 entr%2 to %3")
                           .arg(s.entries.size()).arg(s.entries.size() == 1 ? QStringLiteral("y") : QStringLiteral("ies"),
                                m_ctx->scopePath()));
    }
}

}
