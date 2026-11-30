#pragma once

#include <QJsonObject>
#include <QString>
#include <QStringList>

namespace wl {

struct Adapter
{
    QString id;
    QString usbPath;
    QString permMac;
    QString currentMac;
    QString iface;
    QString phy;
    QString driver;
    QString chip;
    QString serial;
    QString vendorId;
    QString productId;
    QString productName;

    bool present = false;
    bool up = false;
    bool rfkillBlocked = false;
    bool nmManaged = false;
    QString type = QStringLiteral("unknown");
    int channel = 0;
    int frequencyMhz = 0;
    QString width = QStringLiteral("HT20");
    double txPowerDbm = 0.0;
    QString regDomain;

    bool linked = false;
    QString linkSsid;
    int signalDbm = 0;

    QStringList modes;
    QStringList bands;
    bool ht40 = false;
    bool interfaceCombos = false;
    int maxTxPowerDbm = 0;
    QStringList channels;
    QStringList noIrChannels;
    QString rawPhyInfo;

    QString displayName() const;
    QString stateLabel() const;
    QJsonObject toJson() const;
};

}
