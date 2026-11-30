#include "core/Iw.h"
#include "core/Proc.h"

#include <QRegularExpression>

namespace wl {

namespace {

const QRegularExpression &bssRe()
{
    static const QRegularExpression re(
        QStringLiteral(R"(^BSS\s+([0-9a-fA-F:]{17}))"));
    return re;
}

QString toolPath()
{
    static const QString p = findTool(QStringLiteral("iw"));
    return p;
}

}

int Iw::channelForFrequency(int mhz)
{
    if (mhz == 2484)
        return 14;
    if (mhz >= 2412 && mhz <= 2472)
        return (mhz - 2412) / 5 + 1;
    if (mhz >= 5000)
        return (mhz - 5000) / 5;
    return 0;
}

int Iw::frequencyForChannel(int channel)
{
    if (channel == 14)
        return 2484;
    if (channel >= 1 && channel <= 13)
        return 2412 + (channel - 1) * 5;
    return 0;
}

QVector<Iw::DevEntry> Iw::devList()
{
    const QString iw = toolPath();
    if (iw.isEmpty())
        return {};
    const ProcResult r = runProc(iw, {QStringLiteral("dev")}, 4000);
    return r.ok() ? parseDev(r.out) : QVector<DevEntry>{};
}

Iw::IfInfo Iw::devInfo(const QString &iface)
{
    const QString iw = toolPath();
    if (iw.isEmpty() || iface.isEmpty()) {
        IfInfo info;
        info.iface = iface;
        return info;
    }
    const ProcResult r = runProc(iw, {QStringLiteral("dev"), iface, QStringLiteral("info")}, 4000);
    IfInfo info = r.ok() ? parseDevInfo(r.out) : IfInfo{};
    if (info.iface.isEmpty())
        info.iface = iface;
    return info;
}

Iw::PhyCaps Iw::phyInfo(const QString &phy)
{
    const QString iw = toolPath();
    PhyCaps caps;
    if (!iw.isEmpty() && !phy.isEmpty()) {
        const ProcResult r = runProc(iw, {QStringLiteral("phy"), phy, QStringLiteral("info")}, 6000);
        if (r.ok())
            caps = parsePhyInfo(r.out);
    }
    if (caps.phy.isEmpty())
        caps.phy = phy;
    return caps;
}

Iw::LinkInfo Iw::linkInfo(const QString &iface)
{
    const QString iw = toolPath();
    if (iw.isEmpty() || iface.isEmpty())
        return {};
    const ProcResult r = runProc(iw, {QStringLiteral("dev"), iface, QStringLiteral("link")}, 4000);
    return r.ok() ? parseLink(r.out) : LinkInfo{};
}

QString Iw::regDomain(const QString &phy)
{
    const QString iw = toolPath();
    if (iw.isEmpty())
        return QString();
    const ProcResult r = runProc(iw, {QStringLiteral("reg"), QStringLiteral("get")}, 4000);
    return r.ok() ? parseRegDomain(r.out, phy) : QString();
}

QVector<Iw::DevEntry> Iw::parseDev(const QString &raw)
{

    QVector<DevEntry> out;
    QString phy;
    DevEntry cur;
    bool have = false;

    auto flush = [&]() {
        if (have)
            out.push_back(cur);
        cur = DevEntry{};
        have = false;
    };

    const QStringList lines = raw.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString t = line.trimmed();
        if (line.startsWith(QLatin1String("phy#"))) {
            flush();
            phy = QStringLiteral("phy") + line.mid(4).trimmed();
            continue;
        }
        if (t.startsWith(QLatin1String("Interface "))) {
            flush();
            cur.phy = phy;
            cur.iface = t.mid(10).trimmed();
            have = true;
            continue;
        }
        if (t.startsWith(QLatin1String("Unnamed/non-netdev interface"))) {
            flush();
            continue;
        }
        if (!have)
            continue;
        if (t.startsWith(QLatin1String("addr ")))
            cur.mac = t.mid(5).trimmed().toLower();
        else if (t.startsWith(QLatin1String("type ")))
            cur.type = t.mid(5).trimmed();
    }
    flush();
    return out;
}

Iw::IfInfo Iw::parseDevInfo(const QString &raw)
{
    IfInfo info;

    static const QRegularExpression chRe(
        QStringLiteral(R"(channel\s+(\d+)\s+\((\d+)\s+MHz\)(?:,\s*width:\s*([^,]+))?)"));
    static const QRegularExpression txRe(
        QStringLiteral(R"(txpower\s+([\d.]+)\s+dBm)"));

    const QStringList lines = raw.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString t = line.trimmed();
        if (t.startsWith(QLatin1String("Interface ")))
            info.iface = t.mid(10).trimmed();
        else if (t.startsWith(QLatin1String("addr ")))
            info.addr = t.mid(5).trimmed().toLower();
        else if (t.startsWith(QLatin1String("ssid ")))
            info.ssid = t.mid(5).trimmed();
        else if (t.startsWith(QLatin1String("type ")))
            info.type = t.mid(5).trimmed();
        else if (t.startsWith(QLatin1String("channel "))) {
            const auto m = chRe.match(t);
            if (m.hasMatch()) {
                info.channel = m.captured(1).toInt();
                info.frequencyMhz = m.captured(2).toInt();
                info.width = m.captured(3).trimmed();
            }
        } else if (t.startsWith(QLatin1String("txpower "))) {
            const auto m = txRe.match(t);
            if (m.hasMatch())
                info.txPowerDbm = m.captured(1).toDouble();
        }
    }
    return info;
}

Iw::PhyCaps Iw::parsePhyInfo(const QString &raw)
{
    PhyCaps caps;
    caps.raw = raw;

    static const QRegularExpression freqRe(
        QStringLiteral(R"(^\*\s+(\d+)(?:\.\d+)?\s+MHz\s+\[(\d+)\]\s*(.*)$)"));
    static const QRegularExpression dbmRe(QStringLiteral(R"(\(([\d.]+)\s+dBm\))"));
    static const QRegularExpression bandRe(QStringLiteral(R"(^Band\s+(\d+):)"));
    static const QRegularExpression wiphyRe(QStringLiteral(R"(^Wiphy\s+(\S+))"));

    bool inModes = false;
    const QStringList lines = raw.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString t = line.trimmed();
        if (t.isEmpty()) {
            inModes = false;
            continue;
        }

        const auto wm = wiphyRe.match(t);
        if (wm.hasMatch()) {
            caps.phy = wm.captured(1);
            continue;
        }

        if (t.startsWith(QLatin1String("Supported interface modes:"))) {
            inModes = true;
            continue;
        }
        if (inModes) {
            if (t.startsWith(QLatin1Char('*'))) {
                const QString mode = t.mid(1).trimmed();
                if (!caps.modes.contains(mode))
                    caps.modes.append(mode);
                continue;
            }
            inModes = false;
        }

        const auto bm = bandRe.match(t);
        if (bm.hasMatch()) {
            const int n = bm.captured(1).toInt();
            QString band;
            if (n == 1)
                band = QStringLiteral("2.4 GHz");
            else if (n == 2)
                band = QStringLiteral("5 GHz");
            else
                band = QStringLiteral("Band %1").arg(n);
            if (!caps.bands.contains(band))
                caps.bands.append(band);
            continue;
        }

        if (t.contains(QLatin1String("interface combinations are not supported"))) {
            caps.interfaceCombos = false;
            continue;
        }
        if (t.startsWith(QLatin1String("valid interface combinations:"))) {
            caps.interfaceCombos = true;
            continue;
        }

        if (t == QLatin1String("HT20/HT40")) {
            caps.ht40 = true;
            continue;
        }

        const auto fm = freqRe.match(t);
        if (fm.hasMatch()) {
            const int ch = fm.captured(2).toInt();
            const QString flags = fm.captured(3);
            if (ch < 1 || ch > 14)
                continue;
            const QString s = QString::number(ch);
            const bool disabled = flags.contains(QLatin1String("(disabled)"), Qt::CaseInsensitive);
            if (!disabled && !caps.channels.contains(s))
                caps.channels.append(s);
            const bool noIr = flags.contains(QLatin1String("no IR"), Qt::CaseInsensitive);
            if ((disabled || noIr) && !caps.noIrChannels.contains(s))
                caps.noIrChannels.append(s);
            const auto dm = dbmRe.match(flags);
            if (dm.hasMatch())
                caps.maxTxPowerDbm = qMax(caps.maxTxPowerDbm, qRound(dm.captured(1).toDouble()));
        }
    }
    return caps;
}

Iw::LinkInfo Iw::parseLink(const QString &raw)
{
    LinkInfo link;
    static const QRegularExpression connRe(
        QStringLiteral(R"(^Connected to\s+([0-9a-fA-F:]{17}))"));
    static const QRegularExpression sigRe(QStringLiteral(R"(^signal:\s+(-?\d+))"));

    const QStringList lines = raw.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString t = line.trimmed();
        const auto cm = connRe.match(t);
        if (cm.hasMatch()) {
            link.connected = true;
            link.bssid = cm.captured(1).toLower();
            continue;
        }
        if (!link.connected)
            continue;
        if (t.startsWith(QLatin1String("SSID:"))) {
            link.ssid = t.mid(5).trimmed();
        } else {
            const auto sm = sigRe.match(t);
            if (sm.hasMatch())
                link.signalDbm = sm.captured(1).toInt();
        }
    }
    return link;
}

QString Iw::parseRegDomain(const QString &raw, const QString &phy)
{

    static const QRegularExpression countryRe(
        QStringLiteral(R"(^country\s+([A-Z0-9]{2}):)"));

    QString section = QStringLiteral("global");
    QString global;
    QString mine;
    const QString wanted = phy.startsWith(QLatin1String("phy"))
                               ? QStringLiteral("phy#") + phy.mid(3)
                               : QString();

    const QStringList lines = raw.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString t = line.trimmed();
        if (t == QLatin1String("global")) {
            section = QStringLiteral("global");
            continue;
        }
        if (t.startsWith(QLatin1String("phy#"))) {
            section = t.section(QLatin1Char(' '), 0, 0);
            continue;
        }
        const auto m = countryRe.match(t);
        if (!m.hasMatch())
            continue;
        if (section == QLatin1String("global") && global.isEmpty())
            global = m.captured(1);
        else if (!wanted.isEmpty() && section == wanted && mine.isEmpty())
            mine = m.captured(1);
    }
    return mine.isEmpty() ? global : mine;
}

QVector<ScanResult> Iw::parseScan(const QString &raw)
{
    QVector<ScanResult> out;
    ScanResult cur;
    bool have = false;
    bool sawRsn = false;
    bool sawWpa = false;
    bool sawSae = false;

    auto flush = [&]() {
        if (!have)
            return;
        if (cur.channel == 0 && cur.frequencyMhz > 0)
            cur.channel = channelForFrequency(cur.frequencyMhz);
        if (sawSae)
            cur.security = QStringLiteral("WPA3");
        else if (sawRsn)
            cur.security = QStringLiteral("WPA2");
        else if (sawWpa)
            cur.security = QStringLiteral("WPA");
        else
            cur.security = QStringLiteral("open");
        out.push_back(cur);
        cur = ScanResult{};
        have = false;
        sawRsn = sawWpa = sawSae = false;
    };

    const QStringList lines = raw.split(QLatin1Char('\n'));
    for (const QString &rawLine : lines) {
        if (rawLine.startsWith(QLatin1String("BSS "))) {
            flush();
            const auto m = bssRe().match(rawLine);
            if (!m.hasMatch())
                continue;
            cur.bssid = m.captured(1).toLower();
            have = true;
            continue;
        }
        if (!have)
            continue;

        const QString t = rawLine.trimmed();
        if (t.startsWith(QLatin1String("freq:")))
            cur.frequencyMhz = qRound(t.mid(5).trimmed().toDouble());
        else if (t.startsWith(QLatin1String("signal:")))
            cur.signalDbm = qRound(t.mid(7).trimmed().split(QLatin1Char(' ')).first().toDouble());
        else if (t.startsWith(QLatin1String("SSID:")))
            cur.ssid = t.mid(5).trimmed();
        else if (t.startsWith(QLatin1String("DS Parameter set: channel")))
            cur.channel = t.mid(25).trimmed().toInt();
        else if (t.startsWith(QLatin1String("primary channel:")))
            cur.channel = t.mid(16).trimmed().toInt();
        else if (t.startsWith(QLatin1String("RSN:")))
            sawRsn = true;
        else if (t.startsWith(QLatin1String("WPA:")))
            sawWpa = true;
        else if (t.contains(QLatin1String("Authentication suites: SAE")))
            sawSae = true;
        else if (t.startsWith(QLatin1String("HT operation:")))
            cur.width = QStringLiteral("HT");
        else if (t.contains(QLatin1String("STA channel width: 40 MHz")))
            cur.width = QStringLiteral("HT40");
    }
    flush();
    return out;
}

QVector<StationInfo> Iw::parseStations(const QString &raw)
{
    QVector<StationInfo> out;
    StationInfo cur;
    bool have = false;

    static const QRegularExpression stRe(
        QStringLiteral(R"(^Station\s+([0-9a-fA-F:]{17}))"));
    static const QRegularExpression sigRe(
        QStringLiteral(R"(signal:\s+(-?\d+))"));
    static const QRegularExpression numRe(
        QStringLiteral(R"(^(\w[\w ]*?):\s+(\d+))"));

    auto flush = [&]() {
        if (have)
            out.push_back(cur);
        cur = StationInfo{};
        have = false;
    };

    const QStringList lines = raw.split(QLatin1Char('\n'));
    for (const QString &rawLine : lines) {
        const QString t = rawLine.trimmed();
        const auto sm = stRe.match(t);
        if (sm.hasMatch()) {
            flush();
            cur.mac = sm.captured(1).toLower();
            have = true;
            continue;
        }
        if (!have)
            continue;

        if (t.startsWith(QLatin1String("signal:"))) {
            const auto m = sigRe.match(t);
            if (m.hasMatch())
                cur.signalDbm = m.captured(1).toInt();
        } else if (t.startsWith(QLatin1String("rx packets:"))) {
            cur.rxPackets = t.mid(11).trimmed().toLongLong();
        } else if (t.startsWith(QLatin1String("tx packets:"))) {
            cur.txPackets = t.mid(11).trimmed().toLongLong();
        } else if (t.startsWith(QLatin1String("connected time:"))) {
            cur.connectedSeconds = t.mid(15).trimmed().split(QLatin1Char(' ')).first().toDouble();
        }
    }
    flush();
    return out;
}

QVector<SurveyEntry> Iw::parseSurvey(const QString &raw)
{
    QVector<SurveyEntry> out;
    SurveyEntry cur;
    bool have = false;
    double active = 0.0;
    double busy = 0.0;

    auto flush = [&]() {
        if (!have)
            return;
        if (active > 0.0)
            cur.busyPercent = qBound(0.0, busy / active * 100.0, 100.0);
        out.push_back(cur);
        cur = SurveyEntry{};
        active = busy = 0.0;
        have = false;
    };

    const QStringList lines = raw.split(QLatin1Char('\n'));
    for (const QString &rawLine : lines) {
        const QString t = rawLine.trimmed();
        if (t.startsWith(QLatin1String("frequency:"))) {
            flush();
            have = true;
            const QString num = t.mid(10).trimmed().split(QLatin1Char(' ')).first();
            cur.channel = channelForFrequency(num.toInt());
        } else if (!have) {
            continue;
        } else if (t.startsWith(QLatin1String("noise:"))) {
            cur.noiseDbm = t.mid(6).trimmed().split(QLatin1Char(' ')).first().toInt();
        } else if (t.startsWith(QLatin1String("channel active time:"))) {
            active = t.mid(20).trimmed().split(QLatin1Char(' ')).first().toDouble();
        } else if (t.startsWith(QLatin1String("channel busy time:"))) {
            busy = t.mid(18).trimmed().split(QLatin1Char(' ')).first().toDouble();
        }
    }
    flush();
    return out;
}

}
