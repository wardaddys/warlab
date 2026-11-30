#pragma once

#include "core/Iw.h"

#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QHBoxLayout;
class QLabel;
class QPlainTextEdit;
class QComboBox;
class QLineEdit;
class QSlider;
class QSpinBox;
class QCheckBox;
class QPushButton;
class QTableView;
class QTimer;
class QStackedWidget;
class QSortFilterProxyModel;
class QJsonObject;

namespace wl {

struct AppContext;
struct Adapter;
struct DeckFrame;
class AdapterCard;
class BannerBar;
class SegmentedControl;
class CommandPreview;
class Console;
class ArcGauge;
class RingGauge;
class Sparkline;
class LiveChart;
class BarSeries;
class SignalBars;
class ChannelDial;
class StatCard;
class ApModel;
class ClientModel;
class LogModel;
class ScopeModel;

class HomeTab : public QWidget
{
    Q_OBJECT
public:
    explicit HomeTab(AppContext *ctx, QWidget *parent = nullptr);

private:
    void onAdaptersChanged();

    AppContext *m_ctx = nullptr;
    QLabel *m_adapterSummary = nullptr;
    QLabel *m_hint = nullptr;
};

class AdaptersTab : public QWidget
{
    Q_OBJECT
public:
    explicit AdaptersTab(AppContext *ctx, QWidget *parent = nullptr);

public slots:
    void refresh();

private:
    AdapterCard *cardFor(const QString &id);
    void showCapabilities(const Adapter *a);

    AppContext *m_ctx = nullptr;
    BannerBar *m_banner = nullptr;
    QHBoxLayout *m_cardRow = nullptr;
    QVector<AdapterCard *> m_cards;
    QLabel *m_capTitle = nullptr;
    QHBoxLayout *m_chipRow = nullptr;
    QHBoxLayout *m_factRow = nullptr;
    QLabel *m_rawTitle = nullptr;
    QPlainTextEdit *m_raw = nullptr;
    QString m_selected;
    QString m_rawPhy;
    QSet<QString> m_present;
    bool m_haveBaseline = false;
    bool m_scanned = false;
};

class RadioTab : public QWidget
{
    Q_OBJECT
public:
    explicit RadioTab(AppContext *ctx, QWidget *parent = nullptr);

private:
    void onAdaptersChanged();
    void reloadFromAdapter();
    void markDirty();
    void updatePreview();
    void apply();
    void revert();
    const Adapter *current() const;

    AppContext *m_ctx = nullptr;
    SegmentedControl *m_adapterSel = nullptr;
    ChannelDial *m_dial = nullptr;
    ArcGauge *m_powerGauge = nullptr;
    QSlider *m_powerSlider = nullptr;
    SegmentedControl *m_widthSel = nullptr;
    SegmentedControl *m_typeSel = nullptr;
    QComboBox *m_reg = nullptr;
    QLineEdit *m_mac = nullptr;
    QLabel *m_stateLabel = nullptr;
    QLabel *m_pending = nullptr;
    BannerBar *m_banner = nullptr;
    CommandPreview *m_preview = nullptr;
    QPushButton *m_applyBtn = nullptr;
    QPushButton *m_revertBtn = nullptr;
    QStringList m_adapterIds;
    bool m_loading = false;
    bool m_dirty = false;
};

class ScanTab : public QWidget
{
    Q_OBJECT
public:
    explicit ScanTab(AppContext *ctx, QWidget *parent = nullptr);

private:
    void onAdaptersChanged();
    void startScan();
    void onScanFinished(const QJsonObject &reply);
    void rebuildStats();
    void exportCsv();
    void showDetail(int row);
    const Adapter *current() const;

    AppContext *m_ctx = nullptr;
    SegmentedControl *m_adapterSel = nullptr;
    SegmentedControl *m_modeSel = nullptr;
    QPushButton *m_startBtn = nullptr;
    QLineEdit *m_filter = nullptr;
    BannerBar *m_banner = nullptr;
    StatCard *m_apCount = nullptr;
    StatCard *m_strongest = nullptr;
    StatCard *m_openCount = nullptr;
    StatCard *m_topChannel = nullptr;
    BarSeries *m_perChannel = nullptr;
    QTableView *m_table = nullptr;
    ApModel *m_model = nullptr;
    QSortFilterProxyModel *m_proxy = nullptr;
    QLabel *m_detail = nullptr;
    Sparkline *m_detailSpark = nullptr;
    QStringList m_adapterIds;
    QVector<ScanResult> m_results;
    QVector<ScanResult> m_accum;
    int m_pendingScans = 0;
    bool m_scanning = false;
};

class CaptureTab : public QWidget
{
    Q_OBJECT
public:
    explicit CaptureTab(AppContext *ctx, QWidget *parent = nullptr);

private:
    void onAdaptersChanged();
    void toggleRecord();
    void poll();
    void onReply(const QString &action, const QJsonObject &reply);
    const Adapter *current() const;

    AppContext *m_ctx = nullptr;
    SegmentedControl *m_adapterSel = nullptr;
    QComboBox *m_mode = nullptr;
    QComboBox *m_channel = nullptr;
    QPushButton *m_recBtn = nullptr;
    QLabel *m_pathLabel = nullptr;
    QLabel *m_statLabel = nullptr;
    BannerBar *m_banner = nullptr;
    LiveChart *m_pps = nullptr;
    StatCard *m_ppsCard = nullptr;
    StatCard *m_sizeCard = nullptr;
    StatCard *m_elapsedCard = nullptr;
    QTimer *m_pollTimer = nullptr;
    QStringList m_adapterIds;
    bool m_recording = false;
    QString m_outPath;
    qint64 m_lastBytes = 0;
    int m_elapsed = 0;
};

class InjectTab : public QWidget
{
    Q_OBJECT
public:
    explicit InjectTab(AppContext *ctx, QWidget *parent = nullptr);

private:
    void onAdaptersChanged();
    void setArmed(bool armed);
    void tickDisarm();
    void selectAction(int index);
    void updatePreview();
    void run();
    void onReply(const QJsonObject &reply);
    void reloadScope();
    const Adapter *current() const;

    AppContext *m_ctx = nullptr;
    SegmentedControl *m_adapterSel = nullptr;
    QLabel *m_armTitle = nullptr;
    QLabel *m_armSub = nullptr;
    QLabel *m_scopeInfo = nullptr;
    QPushButton *m_armBtn = nullptr;
    RingGauge *m_countdown = nullptr;
    QWidget *m_hero = nullptr;
    QVector<QPushButton *> m_actionCards;
    QComboBox *m_target = nullptr;
    QComboBox *m_client = nullptr;
    QSpinBox *m_count = nullptr;
    QComboBox *m_reason = nullptr;
    QLineEdit *m_ssid = nullptr;
    QLineEdit *m_src = nullptr;

    QWidget *m_rowTarget = nullptr;
    QWidget *m_rowClient = nullptr;
    QWidget *m_rowCount = nullptr;
    QWidget *m_rowReason = nullptr;
    QWidget *m_rowSsid = nullptr;
    QWidget *m_rowSrc = nullptr;
    CommandPreview *m_preview = nullptr;
    Console *m_console = nullptr;
    QPushButton *m_runBtn = nullptr;
    BannerBar *m_banner = nullptr;
    QTimer *m_disarmTimer = nullptr;
    QStringList m_adapterIds;
    QStringList m_actionIds;
    int m_action = 0;
    bool m_armed = false;
    int m_disarmLeft = 0;
};

class ApTab : public QWidget
{
    Q_OBJECT
public:
    explicit ApTab(AppContext *ctx, QWidget *parent = nullptr);

private:
    void onAdaptersChanged();
    void start();
    void stop();
    void poll();
    void onReply(const QString &action, const QJsonObject &reply);
    void updatePreviewConfig();
    const Adapter *current() const;

    AppContext *m_ctx = nullptr;
    SegmentedControl *m_adapterSel = nullptr;
    QPushButton *m_startBtn = nullptr;
    QPushButton *m_stopBtn = nullptr;
    QLabel *m_runState = nullptr;
    RingGauge *m_clients = nullptr;
    QLineEdit *m_ssid = nullptr;
    QComboBox *m_channel = nullptr;
    QComboBox *m_width = nullptr;
    QComboBox *m_country = nullptr;
    QComboBox *m_secMode = nullptr;
    QLineEdit *m_pass = nullptr;
    QCheckBox *m_hidden = nullptr;
    QPlainTextEdit *m_conf = nullptr;
    BannerBar *m_banner = nullptr;
    QTimer *m_pollTimer = nullptr;
    QStringList m_adapterIds;
    bool m_running = false;
};

class AuditTab : public QWidget
{
    Q_OBJECT
public:
    explicit AuditTab(AppContext *ctx, QWidget *parent = nullptr);

private:
    void reload();
    void loadPrivileged();
    void exportSession();
    void addScopeEntry();
    void removeScopeEntry();
    void saveScope();

    AppContext *m_ctx = nullptr;
    SegmentedControl *m_sourceSel = nullptr;
    QLineEdit *m_filter = nullptr;
    QTableView *m_table = nullptr;
    LogModel *m_model = nullptr;
    QSortFilterProxyModel *m_proxy = nullptr;
    QTableView *m_scopeTable = nullptr;
    ScopeModel *m_scopeModel = nullptr;
    QLineEdit *m_scopeLabel = nullptr;
    QLineEdit *m_scopeBssid = nullptr;
    QLineEdit *m_scopeNotes = nullptr;
    BannerBar *m_banner = nullptr;
};

class DeckTab : public QWidget
{
    Q_OBJECT
public:
    explicit DeckTab(AppContext *ctx, QWidget *parent = nullptr);

private:
    void setLink(bool up);
    void onFrame(const DeckFrame &frame);

    AppContext *m_ctx = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_sub = nullptr;
    QPlainTextEdit *m_log = nullptr;
};

}
