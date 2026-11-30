#include "core/AdapterRegistry.h"
#include "core/Audit.h"
#include "core/DeckTelemetry.h"
#include "core/Iw.h"
#include "core/Scope.h"

#include <QtTest/QtTest>

namespace {

QString fixture(const char *name)
{
    QFile f(QStringLiteral(WL_FIXTURES_DIR "/") + QLatin1String(name));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        qFatal("missing fixture %s", name);
    return QString::fromUtf8(f.readAll());
}

wl::Adapter usbAdapter(const QString &usbPath, const QString &permMac, const QString &iface)
{
    wl::Adapter a;
    a.present = true;
    a.usbPath = usbPath;
    a.permMac = permMac;
    a.iface = iface;
    return a;
}

const QString kMacA = QStringLiteral("02:00:00:00:00:01");
const QString kMacB = QStringLiteral("02:00:00:00:00:02");

QString idOf(const QVector<wl::Adapter> &v, const QString &mac)
{
    for (const wl::Adapter &a : v) {
        if (a.permMac == mac)
            return a.id;
    }
    return QString();
}

}

using namespace wl;

class TstCore : public QObject
{
    Q_OBJECT

private slots:
    void bssidValidation();
    void scopeContains();
    void channelMaths();
    void auditRoundTrip();
    void parseScanFixture();

    void parseDevFixture();
    void parseDevInfoFixture();
    void parsePhyInfoFixture();
    void parseRegDomainFixture();
    void parseLinkFixtures();

    void identityFirstScanByUsbPath();
    void identityReplugAnyOrder();
    void identityIgnoresIfaceAndCurrentMac();
    void identityPortMove();
    void identityUnknownPermMac();
    void identityPersistence();

    void parseDeckTelemetry();
};

void TstCore::bssidValidation()
{
    QVERIFY(Scope::validBssid(QStringLiteral("aa:bb:cc:dd:ee:ff")));
    QVERIFY(Scope::validBssid(QStringLiteral("AA:BB:CC:DD:EE:FF")));
    QVERIFY(!Scope::validBssid(QStringLiteral("aa:bb:cc:dd:ee")));
    QVERIFY(!Scope::validBssid(QStringLiteral("zz:bb:cc:dd:ee:ff")));
    QVERIFY(!Scope::validBssid(QString()));
    QCOMPARE(Scope::normaliseBssid(QStringLiteral("  AA:bB:cc:DD:ee:FF ")),
             QStringLiteral("aa:bb:cc:dd:ee:ff"));
}

void TstCore::scopeContains()
{
    Scope s;
    ScopeEntry e;
    e.label = QStringLiteral("lab AP");
    e.bssid = QStringLiteral("AA:BB:CC:DD:EE:FF");
    s.add(e);

    QVERIFY(!s.isEmpty());
    QCOMPARE(s.entries.size(), 1);
    QVERIFY(s.contains(QStringLiteral("aa:bb:cc:dd:ee:ff")));
    QVERIFY(!s.contains(QStringLiteral("11:22:33:44:55:66")));
    QVERIFY(s.removeBssid(QStringLiteral("aa:bb:cc:dd:ee:ff")));
    QVERIFY(s.isEmpty());
}

void TstCore::channelMaths()
{
    QCOMPARE(Iw::frequencyForChannel(1), 2412);
    QCOMPARE(Iw::frequencyForChannel(6), 2437);
    QCOMPARE(Iw::frequencyForChannel(11), 2462);
    QCOMPARE(Iw::frequencyForChannel(14), 2484);
    QCOMPARE(Iw::channelForFrequency(2412), 1);
    QCOMPARE(Iw::channelForFrequency(2437), 6);
    QCOMPARE(Iw::channelForFrequency(2484), 14);

    for (int ch = 1; ch <= 14; ++ch)
        QCOMPARE(Iw::channelForFrequency(Iw::frequencyForChannel(ch)), ch);
}

void TstCore::auditRoundTrip()
{
    AuditRecord r;
    r.actor = QStringLiteral("helper");
    r.adapter = QStringLiteral("A");
    r.usbPath = QStringLiteral("1-2");
    r.action = QStringLiteral("radio.set_channel");
    r.target = QStringLiteral("aa:bb:cc:dd:ee:ff");
    r.risk = QStringLiteral("C");
    r.result = QStringLiteral("ok");
    r.argv = {QStringLiteral("iw"), QStringLiteral("dev"), QStringLiteral("wlan1"),
              QStringLiteral("set"), QStringLiteral("channel"), QStringLiteral("6")};
    r.exit = 0;

    const AuditRecord back = AuditRecord::fromJson(r.toJson());
    QCOMPARE(back.actor, r.actor);
    QCOMPARE(back.action, r.action);
    QCOMPARE(back.adapter, r.adapter);
    QCOMPARE(back.risk, r.risk);
    QCOMPARE(back.result, r.result);
    QCOMPARE(back.argv, r.argv);
    QCOMPARE(back.exit, r.exit);
}

void TstCore::parseScanFixture()
{

    const QString raw = QStringLiteral(
        "BSS aa:bb:cc:dd:ee:ff(on wlan1)\n"
        "\tfreq: 2437\n"
        "\tsignal: -42.00 dBm\n"
        "\tSSID: lab-ap\n"
        "\tDS Parameter set: channel 6\n"
        "\tRSN:\t * Version: 1\n"
        "BSS 11:22:33:44:55:66(on wlan1)\n"
        "\tfreq: 2412\n"
        "\tsignal: -70.00 dBm\n"
        "\tSSID: open-net\n");

    const QVector<ScanResult> aps = Iw::parseScan(raw);
    QCOMPARE(aps.size(), 2);

    QCOMPARE(aps[0].bssid, QStringLiteral("aa:bb:cc:dd:ee:ff"));
    QCOMPARE(aps[0].ssid, QStringLiteral("lab-ap"));
    QCOMPARE(aps[0].channel, 6);
    QCOMPARE(aps[0].signalDbm, -42);
    QCOMPARE(aps[0].security, QStringLiteral("WPA2"));

    QCOMPARE(aps[1].bssid, QStringLiteral("11:22:33:44:55:66"));
    QCOMPARE(aps[1].channel, 1);
    QCOMPARE(aps[1].security, QStringLiteral("open"));
}

void TstCore::parseDevFixture()
{
    const auto devs = Iw::parseDev(fixture("iw_dev.txt"));
    QCOMPARE(devs.size(), 2);

    QCOMPARE(devs[0].iface, QStringLiteral("wlan1"));
    QCOMPARE(devs[0].phy, QStringLiteral("phy10"));
    QCOMPARE(devs[0].type, QStringLiteral("managed"));

    QCOMPARE(devs[0].mac, QStringLiteral("02:00:00:00:00:11"));

    QCOMPARE(devs[1].iface, QStringLiteral("wlan0"));
    QCOMPARE(devs[1].phy, QStringLiteral("phy0"));
    QCOMPARE(devs[1].type, QStringLiteral("managed"));
    QCOMPARE(devs[1].mac, QStringLiteral("02:00:00:00:00:10"));
}

void TstCore::parseDevInfoFixture()
{
    const Iw::IfInfo info = Iw::parseDevInfo(fixture("iw_dev_info_wlan1_managed.txt"));
    QCOMPARE(info.iface, QStringLiteral("wlan1"));
    QCOMPARE(info.addr, QStringLiteral("02:00:00:00:00:11"));
    QCOMPARE(info.type, QStringLiteral("managed"));
    QCOMPARE(info.txPowerDbm, 20.0);
    QCOMPARE(info.channel, 0);
    QVERIFY(info.ssid.isEmpty());

    const Iw::IfInfo ch = Iw::parseDevInfo(QStringLiteral(
        "Interface wlan1\n\ttype monitor\n\tchannel 6 (2437 MHz), width: 20 MHz (no HT), center1: 2437 MHz\n"));
    QCOMPARE(ch.type, QStringLiteral("monitor"));
    QCOMPARE(ch.channel, 6);
    QCOMPARE(ch.frequencyMhz, 2437);
    QCOMPARE(ch.width, QStringLiteral("20 MHz (no HT)"));
}

void TstCore::parsePhyInfoFixture()
{
    const Iw::PhyCaps caps = Iw::parsePhyInfo(fixture("iw_phy_info_rtl8192eu.txt"));
    QCOMPARE(caps.phy, QStringLiteral("phy10"));

    QCOMPARE(caps.modes, (QStringList{QStringLiteral("managed"), QStringLiteral("AP"),
                                      QStringLiteral("AP/VLAN"), QStringLiteral("monitor")}));
    QCOMPARE(caps.bands, QStringList{QStringLiteral("2.4 GHz")});
    QVERIFY(caps.ht40);
    QVERIFY(!caps.interfaceCombos);

    QCOMPARE(caps.maxTxPowerDbm, 20);
    QCOMPARE(caps.channels.size(), 14);
    QCOMPARE(caps.channels.first(), QStringLiteral("1"));
    QCOMPARE(caps.channels.last(), QStringLiteral("14"));

    QCOMPARE(caps.noIrChannels, (QStringList{QStringLiteral("12"), QStringLiteral("14")}));
    QVERIFY(caps.raw.startsWith(QLatin1String("Wiphy phy10")));

    const Iw::PhyCaps ht20 = Iw::parsePhyInfo(QStringLiteral(
        "Wiphy phy3\n\tBand 1:\n\t\tCapabilities: 0x0c\n\t\t\tHT20\n"
        "\t\tHT TX/RX MCS rate indexes supported: 0-7\n"
        "\t\tFrequencies:\n\t\t\t* 2412.0 MHz [1] (disabled)\n\t\t\t* 2417.0 MHz [2] (16.0 dBm)\n"));
    QVERIFY(!ht20.ht40);
    QCOMPARE(ht20.channels, QStringList{QStringLiteral("2")});
    QCOMPARE(ht20.noIrChannels, QStringList{QStringLiteral("1")});
    QCOMPARE(ht20.maxTxPowerDbm, 16);
}

void TstCore::parseRegDomainFixture()
{
    const QString raw = fixture("iw_reg_get.txt");
    QCOMPARE(Iw::parseRegDomain(raw), QStringLiteral("00"));
    QCOMPARE(Iw::parseRegDomain(raw, QStringLiteral("phy10")), QStringLiteral("00"));
    QCOMPARE(Iw::parseRegDomain(raw, QStringLiteral("phy0")), QStringLiteral("PK"));
}

void TstCore::parseLinkFixtures()
{
    const Iw::LinkInfo none = Iw::parseLink(fixture("iw_link_not_connected.txt"));
    QVERIFY(!none.connected);
    QCOMPARE(none.signalDbm, 0);

    const Iw::LinkInfo up = Iw::parseLink(fixture("iw_link_connected.txt"));
    QVERIFY(up.connected);
    QCOMPARE(up.bssid, QStringLiteral("00:00:5e:00:53:a2"));
    QCOMPARE(up.ssid, QStringLiteral("example-net"));
    QCOMPARE(up.signalDbm, -60);
}

void TstCore::identityFirstScanByUsbPath()
{
    AdapterRegistry reg;

    QVector<Adapter> scan = {usbAdapter("1-3", kMacB, "wlan1"), usbAdapter("1-2", kMacA, "wlan2")};
    QVERIFY(reg.assignIds(scan));
    QCOMPARE(idOf(scan, kMacA), QStringLiteral("A"));
    QCOMPARE(idOf(scan, kMacB), QStringLiteral("B"));
}

void TstCore::identityReplugAnyOrder()
{
    AdapterRegistry reg;
    QVector<Adapter> both = {usbAdapter("1-2", kMacA, "wlan1"), usbAdapter("1-3", kMacB, "wlan2")};
    reg.assignIds(both);

    const QVector<QVector<QString>> sequences = {
        {kMacA}, {kMacB}, {}, {kMacB}, {kMacB, kMacA}, {kMacA}, {}, {kMacA}, {kMacA, kMacB},
    };
    for (const auto &present : sequences) {
        QVector<Adapter> scan;
        for (const QString &mac : present)
            scan.push_back(usbAdapter(mac == kMacA ? "1-2" : "1-3", mac, "wlanX"));
        QVERIFY(!reg.assignIds(scan));
        for (const Adapter &a : scan)
            QCOMPARE(a.id, a.permMac == kMacA ? QStringLiteral("A") : QStringLiteral("B"));
    }

    AdapterRegistry onlyB;
    QVector<Adapter> b = {usbAdapter("1-3", kMacB, "wlan1")};
    onlyB.assignIds(b);
    QVector<Adapter> later = {usbAdapter("1-2", kMacA, "wlan2"), usbAdapter("1-3", kMacB, "wlan1")};
    onlyB.assignIds(later);
    QCOMPARE(idOf(later, kMacB), QStringLiteral("A"));
    QCOMPARE(idOf(later, kMacA), QStringLiteral("B"));
}

void TstCore::identityIgnoresIfaceAndCurrentMac()
{
    AdapterRegistry reg;
    QVector<Adapter> first = {usbAdapter("1-2", kMacA, "wlan1"), usbAdapter("1-3", kMacB, "wlan2")};
    first[0].currentMac = QStringLiteral("02:00:00:00:00:12");
    reg.assignIds(first);

    QVector<Adapter> second = {usbAdapter("1-2", kMacA, "wlan2"), usbAdapter("1-3", kMacB, "wlan1")};
    second[0].currentMac = QStringLiteral("02:00:00:00:00:11");
    second[1].currentMac = QStringLiteral("02:00:00:00:00:13");
    reg.assignIds(second);
    QCOMPARE(idOf(second, kMacA), QStringLiteral("A"));
    QCOMPARE(idOf(second, kMacB), QStringLiteral("B"));
}

void TstCore::identityPortMove()
{
    AdapterRegistry reg;
    QVector<Adapter> both = {usbAdapter("1-2", kMacA, "wlan1"), usbAdapter("1-3", kMacB, "wlan2")};
    reg.assignIds(both);

    QVector<Adapter> swapped = {usbAdapter("1-2", kMacB, "wlan1"), usbAdapter("1-3", kMacA, "wlan2")};
    QVERIFY(reg.assignIds(swapped));
    QCOMPARE(idOf(swapped, kMacA), QStringLiteral("A"));
    QCOMPARE(idOf(swapped, kMacB), QStringLiteral("B"));
    QCOMPARE(reg.knownById(QStringLiteral("A"))->usbPath, QStringLiteral("1-3"));
    QCOMPARE(reg.knownById(QStringLiteral("B"))->usbPath, QStringLiteral("1-2"));
}

void TstCore::identityUnknownPermMac()
{
    AdapterRegistry reg;
    QVector<Adapter> scan = {usbAdapter("1-2", QString(), "wlan1"), usbAdapter("1-3", kMacB, "wlan2")};
    reg.assignIds(scan);
    QCOMPARE(scan[0].id, QStringLiteral("?"));
    QCOMPARE(scan[1].id, QStringLiteral("A"));
    QCOMPARE(reg.known().size(), 1);
}

void TstCore::identityPersistence()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("adapters.json"));

    {
        AdapterRegistry reg;
        QVERIFY(reg.setPersistPath(path));
        QVector<Adapter> both = {usbAdapter("1-2", kMacA, "wlan1"), usbAdapter("1-3", kMacB, "wlan2")};
        reg.assignIds(both);
        QVERIFY(QFileInfo::exists(path));
    }

    AdapterRegistry reg;
    QVERIFY(reg.setPersistPath(path));
    QCOMPARE(reg.known().size(), 2);
    QVector<Adapter> onlyB = {usbAdapter("1-3", kMacB, "wlan1")};
    QVERIFY(!reg.assignIds(onlyB));
    QCOMPARE(onlyB[0].id, QStringLiteral("B"));

    QFile bad(path);
    QVERIFY(bad.open(QIODevice::WriteOnly | QIODevice::Truncate));
    bad.write("{\"adapters\":[{\"id\":\"A\",\"perm_mac\":\"x\"},"
              "{\"id\":\"A\",\"perm_mac\":\"02:00:00:00:00:02\"},"
              "{\"id\":\"A\",\"perm_mac\":\"02:00:00:00:00:01\"}]}");
    bad.close();
    AdapterRegistry reg2;
    QVERIFY(reg2.load(path));
    QCOMPARE(reg2.known().size(), 1);
}

void TstCore::parseDeckTelemetry()
{
    const DeckFrame f = DeckTelemetry::parseLine(
        QStringLiteral("LXVEOS/1 verify bssid=00:00:5e:00:53:a2 result=deauth_seen n=3"));
    QVERIFY(f.valid);
    QCOMPARE(f.type, QStringLiteral("verify"));
    QCOMPARE(f.value(QStringLiteral("bssid")), QStringLiteral("00:00:5e:00:53:a2"));
    QCOMPARE(f.value(QStringLiteral("result")), QStringLiteral("deauth_seen"));
    QCOMPARE(f.value(QStringLiteral("n")), QStringLiteral("3"));
    QCOMPARE(f.value(QStringLiteral("missing"), QStringLiteral("-")), QStringLiteral("-"));

    QVERIFY(!DeckTelemetry::parseLine(QStringLiteral("garbage line")).valid);
    QVERIFY(!DeckTelemetry::parseLine(QStringLiteral("LXVEOS/1")).valid);
    QVERIFY(DeckTelemetry::parseLine(QStringLiteral("LXVEOS/1 status")).valid);
}

QTEST_MAIN(TstCore)
#include "tst_core.moc"
