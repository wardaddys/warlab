#include "core/AdapterRegistry.h"
#include "core/Iw.h"
#include "core/Proc.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>

#include <algorithm>

namespace wl {

namespace {

QString readSys(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(f.readAll()).trimmed();
}

QString chipFor(const QString &vendorId, const QString &productId, const QString &productName)
{
    if (vendorId.compare(QLatin1String("0bda"), Qt::CaseInsensitive) == 0) {
        if (productId.compare(QLatin1String("818b"), Qt::CaseInsensitive) == 0)
            return QStringLiteral("RTL8192EU");
        if (productId.compare(QLatin1String("8179"), Qt::CaseInsensitive) == 0)
            return QStringLiteral("RTL8188EU");
        if (productId.compare(QLatin1String("8178"), Qt::CaseInsensitive) == 0)
            return QStringLiteral("RTL8188CU");
        return QStringLiteral("Realtek %1").arg(productId);
    }
    return productName.isEmpty() ? QStringLiteral("unknown") : productName;
}

QString permanentMac(const QString &iface)
{

    const QString phyMac = readSys(QStringLiteral("/sys/class/net/%1/phy80211/macaddress").arg(iface)).toLower();
    if (phyMac.count(QLatin1Char(':')) == 5 && phyMac != QLatin1String("00:00:00:00:00:00"))
        return phyMac;

    const QString ethtool = findTool(QStringLiteral("ethtool"));
    if (!ethtool.isEmpty()) {
        const ProcResult r = runProc(ethtool, {QStringLiteral("-P"), iface}, 3000);
        const QString line = r.out.trimmed();
        const int idx = line.indexOf(QLatin1String("Permanent address:"));
        if (r.ok() && idx >= 0) {
            const QString mac = line.mid(idx + 18).trimmed().toLower();
            if (mac.count(QLatin1Char(':')) == 5)
                return mac;
        }
    }

    return QString();
}

bool rfkillBlocked(const QString &iface)
{

    const QDir phyDir(QStringLiteral("/sys/class/net/%1/phy80211").arg(iface));
    const QStringList rf = phyDir.entryList({QStringLiteral("rfkill*")}, QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : rf) {
        const QString base = phyDir.filePath(entry);
        if (readSys(base + QStringLiteral("/soft")) == QLatin1String("1") ||
            readSys(base + QStringLiteral("/hard")) == QLatin1String("1"))
            return true;
    }
    return false;
}

bool isUsbBacked(const QString &iface)
{
    const QString subsystem = QFileInfo(QStringLiteral("/sys/class/net/%1/device/subsystem").arg(iface))
                                  .canonicalFilePath().section(QLatin1Char('/'), -1);
    return subsystem == QLatin1String("usb");
}

bool isAdminUp(const QString &iface)
{

    bool ok = false;
    const uint flags = readSys(QStringLiteral("/sys/class/net/%1/flags").arg(iface)).toUInt(&ok, 16);
    return ok && (flags & 0x1u);
}

QString letterFor(int i) { return QString(QChar(char16_t(u'A' + i))); }

}

bool AdapterRegistry::assignIds(QVector<Adapter> &adapters)
{
    bool changed = false;

    QSet<QString> taken;
    for (const KnownAdapter &k : std::as_const(m_known))
        taken.insert(k.id);

    QVector<Adapter *> fresh;
    for (Adapter &a : adapters) {
        if (a.permMac.isEmpty()) {
            a.id = QStringLiteral("?");
            continue;
        }
        auto it = m_known.find(a.permMac);
        if (it == m_known.end()) {
            fresh.push_back(&a);
            continue;
        }
        a.id = it->id;
        if (it->usbPath != a.usbPath && !a.usbPath.isEmpty()) {
            it->usbPath = a.usbPath;
            changed = true;
        }
    }

    std::sort(fresh.begin(), fresh.end(),
              [](const Adapter *x, const Adapter *y) { return x->usbPath < y->usbPath; });
    for (Adapter *a : fresh) {
        QString letter;
        for (int i = 0; i < 26 && letter.isEmpty(); ++i) {
            if (!taken.contains(letterFor(i)))
                letter = letterFor(i);
        }
        if (letter.isEmpty()) {
            a->id = QStringLiteral("?");
            continue;
        }
        taken.insert(letter);
        a->id = letter;
        m_known.insert(a->permMac, KnownAdapter{letter, a->permMac, a->usbPath});
        changed = true;
    }

    if (changed && !m_persistPath.isEmpty())
        save(m_persistPath);
    return changed;
}

QVector<KnownAdapter> AdapterRegistry::known() const
{
    QVector<KnownAdapter> out(m_known.cbegin(), m_known.cend());
    std::sort(out.begin(), out.end(),
              [](const KnownAdapter &x, const KnownAdapter &y) { return x.id < y.id; });
    return out;
}

const KnownAdapter *AdapterRegistry::knownById(const QString &id) const
{
    for (const KnownAdapter &k : m_known) {
        if (k.id == id)
            return &k;
    }
    return nullptr;
}

bool AdapterRegistry::setPersistPath(const QString &path)
{
    m_persistPath = path;
    return QFileInfo::exists(path) ? load(path) : true;
}

bool AdapterRegistry::load(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return false;

    QHash<QString, KnownAdapter> loaded;
    QSet<QString> letters;
    const QJsonArray arr = doc.object().value(QStringLiteral("adapters")).toArray();
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        KnownAdapter k;
        k.id = o.value(QStringLiteral("id")).toString();
        k.permMac = o.value(QStringLiteral("perm_mac")).toString().toLower();
        k.usbPath = o.value(QStringLiteral("usb_path")).toString();

        if (k.id.size() != 1 || k.permMac.count(QLatin1Char(':')) != 5 ||
            letters.contains(k.id) || loaded.contains(k.permMac))
            continue;
        letters.insert(k.id);
        loaded.insert(k.permMac, k);
    }
    m_known = loaded;
    return true;
}

bool AdapterRegistry::save(const QString &path) const
{
    QJsonArray arr;
    for (const KnownAdapter &k : known()) {
        QJsonObject o;
        o[QStringLiteral("id")] = k.id;
        o[QStringLiteral("perm_mac")] = k.permMac;
        o[QStringLiteral("usb_path")] = k.usbPath;
        arr.append(o);
    }
    QJsonObject root;
    root[QStringLiteral("note")] =
        QStringLiteral("warlab adapter letters, keyed by permanent MAC. Delete to re-letter.");
    root[QStringLiteral("adapters")] = arr;

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

QVector<Adapter> AdapterRegistry::scan()
{
    QVector<Adapter> out;

    const QDir netDir(QStringLiteral("/sys/class/net"));
    const QStringList ifaces = netDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);

    QHash<QString, QString> iwType;
    for (const Iw::DevEntry &d : Iw::devList())
        iwType.insert(d.iface, d.type);

    struct Candidate
    {
        QString iface;
        QString usbDir;
        QString usbPath;
    };
    QVector<Candidate> candidates;

    for (const QString &iface : ifaces) {
        const QString link = QStringLiteral("/sys/class/net/%1/device").arg(iface);
        if (!QFileInfo::exists(link))
            continue;
        if (!QFileInfo::exists(QStringLiteral("/sys/class/net/%1/phy80211").arg(iface)))
            continue;

        if (!isUsbBacked(iface))
            continue;

        const QString devPath = QFileInfo(link).canonicalFilePath();
        if (devPath.isEmpty())
            continue;

        const QString usbDir = QFileInfo(devPath).absolutePath();
        candidates.push_back({iface, usbDir, QFileInfo(usbDir).fileName()});
    }

    std::sort(candidates.begin(), candidates.end(),
              [](const Candidate &a, const Candidate &b) { return a.usbPath < b.usbPath; });

    for (const Candidate &c : candidates) {
        Adapter a;
        a.present = true;
        a.iface = c.iface;
        a.usbPath = c.usbPath;
        a.vendorId = readSys(c.usbDir + QStringLiteral("/idVendor"));
        a.productId = readSys(c.usbDir + QStringLiteral("/idProduct"));
        a.serial = readSys(c.usbDir + QStringLiteral("/serial"));
        a.productName = readSys(c.usbDir + QStringLiteral("/product"));
        a.chip = chipFor(a.vendorId, a.productId, a.productName);
        a.permMac = permanentMac(c.iface);

        const QString phyLink = QStringLiteral("/sys/class/net/%1/phy80211").arg(c.iface);
        a.phy = QFileInfo(phyLink).canonicalFilePath().section(QLatin1Char('/'), -1);

        const QString driverLink = QStringLiteral("/sys/class/net/%1/device/driver").arg(c.iface);
        a.driver = QFileInfo(driverLink).canonicalFilePath().section(QLatin1Char('/'), -1);

        const Iw::IfInfo info = Iw::devInfo(c.iface);
        a.currentMac = info.addr.isEmpty()
                           ? readSys(QStringLiteral("/sys/class/net/%1/address").arg(c.iface)).toLower()
                           : info.addr;
        a.type = info.type.isEmpty() ? iwType.value(c.iface, QStringLiteral("unknown")) : info.type;
        a.channel = info.channel;
        a.frequencyMhz = info.frequencyMhz;
        a.width = info.width.isEmpty() ? QStringLiteral("HT20") : info.width;
        a.txPowerDbm = info.txPowerDbm;
        a.regDomain = Iw::regDomain(a.phy);
        a.rfkillBlocked = rfkillBlocked(c.iface);
        a.up = isAdminUp(c.iface);

        if (a.up && a.type == QLatin1String("managed")) {
            const Iw::LinkInfo link = Iw::linkInfo(c.iface);
            a.linked = link.connected;
            a.linkSsid = link.ssid;
            a.signalDbm = link.signalDbm;
        }

        const Iw::PhyCaps caps = Iw::phyInfo(a.phy);
        a.modes = caps.modes;
        a.bands = caps.bands;
        a.ht40 = caps.ht40;
        a.interfaceCombos = caps.interfaceCombos;
        a.maxTxPowerDbm = caps.maxTxPowerDbm;
        a.channels = caps.channels;
        a.noIrChannels = caps.noIrChannels;
        a.rawPhyInfo = caps.raw;

        out.push_back(a);
    }

    assignIds(out);
    return out;
}

void AdapterRegistry::refreshLinkState(QVector<Adapter> &adapters) const
{
    for (Adapter &a : adapters) {
        if (!a.present)
            continue;
        const Iw::IfInfo info = Iw::devInfo(a.iface);
        a.currentMac = info.addr;
        a.type = info.type;
        a.channel = info.channel;
        a.frequencyMhz = info.frequencyMhz;
        if (!info.width.isEmpty())
            a.width = info.width;
        a.txPowerDbm = info.txPowerDbm;
        a.up = isAdminUp(a.iface);
    }
}

}
