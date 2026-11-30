#include "core/Adapter.h"

#include <QJsonArray>

namespace wl {

QString Adapter::displayName() const
{
    if (!id.isEmpty())
        return QStringLiteral("Adapter %1").arg(id);
    if (!usbPath.isEmpty())
        return QStringLiteral("Adapter (%1)").arg(usbPath);
    return QStringLiteral("Adapter");
}

QString Adapter::stateLabel() const
{
    if (!present)
        return QStringLiteral("absent");
    if (type == QLatin1String("monitor"))
        return QStringLiteral("monitor");
    if (type == QLatin1String("__ap") || type == QLatin1String("AP"))
        return QStringLiteral("AP");
    if (type == QLatin1String("ibss"))
        return QStringLiteral("IBSS");
    if (type == QLatin1String("managed"))
        return up ? QStringLiteral("managed") : QStringLiteral("down");
    if (type.isEmpty() || type == QLatin1String("unknown"))
        return up ? QStringLiteral("up") : QStringLiteral("down");
    return type;
}

QJsonObject Adapter::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("id")] = id;
    o[QStringLiteral("usb_path")] = usbPath;
    o[QStringLiteral("perm_mac")] = permMac;
    o[QStringLiteral("current_mac")] = currentMac;
    o[QStringLiteral("iface")] = iface;
    o[QStringLiteral("phy")] = phy;
    o[QStringLiteral("driver")] = driver;
    o[QStringLiteral("chip")] = chip;
    o[QStringLiteral("serial")] = serial;
    o[QStringLiteral("vendor_id")] = vendorId;
    o[QStringLiteral("product_id")] = productId;
    o[QStringLiteral("product_name")] = productName;
    o[QStringLiteral("present")] = present;
    o[QStringLiteral("up")] = up;
    o[QStringLiteral("rfkill_blocked")] = rfkillBlocked;
    o[QStringLiteral("nm_managed")] = nmManaged;
    o[QStringLiteral("type")] = type;
    o[QStringLiteral("channel")] = channel;
    o[QStringLiteral("frequency_mhz")] = frequencyMhz;
    o[QStringLiteral("width")] = width;
    o[QStringLiteral("tx_power_dbm")] = txPowerDbm;
    o[QStringLiteral("reg_domain")] = regDomain;
    o[QStringLiteral("linked")] = linked;
    o[QStringLiteral("link_ssid")] = linkSsid;
    o[QStringLiteral("signal_dbm")] = signalDbm;
    o[QStringLiteral("modes")] = QJsonArray::fromStringList(modes);
    o[QStringLiteral("bands")] = QJsonArray::fromStringList(bands);
    o[QStringLiteral("ht40")] = ht40;
    o[QStringLiteral("interface_combos")] = interfaceCombos;
    o[QStringLiteral("max_tx_power_dbm")] = maxTxPowerDbm;
    o[QStringLiteral("channels")] = QJsonArray::fromStringList(channels);
    o[QStringLiteral("no_ir_channels")] = QJsonArray::fromStringList(noIrChannels);
    return o;
}

}
