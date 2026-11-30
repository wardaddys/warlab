#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace wl {

struct ScanResult
{
    QString bssid;
    QString ssid;
    int channel = 0;
    int frequencyMhz = 0;
    int signalDbm = 0;
    QString security = QStringLiteral("open");
    QString width = QStringLiteral("20 MHz");
};

struct StationInfo
{
    QString mac;
    QString bssid;
    int signalDbm = 0;
    qint64 rxPackets = 0;
    qint64 txPackets = 0;
    double connectedSeconds = 0.0;
    QString hostname;
    QString ip;
};

struct SurveyEntry
{
    int channel = 0;
    double busyPercent = 0.0;
    int noiseDbm = 0;
};

class Iw
{
public:
    struct DevEntry
    {
        QString iface;
        QString phy;
        QString mac;
        QString type;
    };

    struct IfInfo
    {
        QString iface;
        QString addr;
        QString type;
        QString ssid;
        int channel = 0;
        int frequencyMhz = 0;
        QString width;
        double txPowerDbm = 0.0;
    };

    struct PhyCaps
    {
        QString phy;
        QStringList modes;
        QStringList bands;
        bool ht40 = false;
        bool interfaceCombos = false;
        int maxTxPowerDbm = 0;
        QStringList channels;
        QStringList noIrChannels;
        QString raw;
    };

    struct LinkInfo
    {
        bool connected = false;
        QString bssid;
        QString ssid;
        int signalDbm = 0;
    };

    static QVector<DevEntry> devList();
    static IfInfo devInfo(const QString &iface);
    static PhyCaps phyInfo(const QString &phy);
    static LinkInfo linkInfo(const QString &iface);

    static QString regDomain(const QString &phy = QString());

    static QVector<DevEntry> parseDev(const QString &raw);
    static IfInfo parseDevInfo(const QString &raw);
    static PhyCaps parsePhyInfo(const QString &raw);
    static LinkInfo parseLink(const QString &raw);
    static QString parseRegDomain(const QString &raw, const QString &phy = QString());

    static QVector<ScanResult> parseScan(const QString &raw);
    static QVector<StationInfo> parseStations(const QString &raw);
    static QVector<SurveyEntry> parseSurvey(const QString &raw);

    static int channelForFrequency(int mhz);
    static int frequencyForChannel(int channel);
};

}
