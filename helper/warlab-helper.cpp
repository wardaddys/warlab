#include "core/Audit.h"
#include "core/Proc.h"
#include "core/Scope.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <QDateTime>

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <deque>
#include <fcntl.h>
#include <iostream>
#include <poll.h>
#include <string>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

using namespace wl;

namespace {

const QString kRunDir     = QStringLiteral("/run/warlab");
const QString kLogDir     = QStringLiteral("/var/log/warlab");
const QString kAuditPath  = QStringLiteral("/var/log/warlab/audit.jsonl");
const QString kScopePath  = QStringLiteral("/etc/warlab/scope.json");
const QString kCaptureDir = QStringLiteral("/var/lib/warlab/captures");

struct Reply
{
    bool ok = false;
    int exit = 0;
    QString out;
    QString err;
    QString error;
    QJsonObject data;
    QStringList argv;
};

Reply g_reply;
QString g_action;
QString g_adapter;
QString g_usbPath;
QString g_target;
QString g_risk = QStringLiteral("C");
QString g_note;

void printReply()
{
    QJsonObject o;
    o[QStringLiteral("ok")] = g_reply.ok;
    o[QStringLiteral("exit")] = g_reply.exit;
    o[QStringLiteral("argv")] = QJsonArray::fromStringList(g_reply.argv);
    o[QStringLiteral("stdout")] = g_reply.out;
    o[QStringLiteral("stderr")] = g_reply.err;
    o[QStringLiteral("error")] = g_reply.error;
    o[QStringLiteral("data")] = g_reply.data;
    const QByteArray json = QJsonDocument(o).toJson(QJsonDocument::Compact);
    std::fwrite(json.constData(), 1, static_cast<size_t>(json.size()), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

void writeAudit()
{
    AuditRecord r;
    r.actor = QStringLiteral("helper");
    r.adapter = g_adapter;
    r.usbPath = g_usbPath;
    r.action = g_action;
    r.target = g_target;
    r.risk = g_risk;
    r.result = g_reply.ok ? QStringLiteral("ok") : QStringLiteral("failed");
    r.argv = g_reply.argv;
    r.exit = g_reply.exit;
    r.stdoutText = g_reply.out;
    r.stderrText = g_reply.err.isEmpty() ? g_reply.error : g_reply.err;
    r.note = g_note;
    QDir().mkpath(kLogDir);
    AuditLog log(kAuditPath);
    log.append(r);
}

[[noreturn]] void finish()
{
    writeAudit();
    printReply();
    std::exit(0);
}

[[noreturn]] void refuse(const QString &message, const QString &kind = QStringLiteral("failed"))
{
    g_reply.ok = false;
    g_reply.error = message;
    if (kind == QLatin1String("denied"))
        g_reply.exit = 1;
    finish();
}

bool isMac(const QString &s)
{
    static const QRegularExpression re(QStringLiteral(R"(^[0-9a-f]{2}(:[0-9a-f]{2}){5}$)"));
    return re.match(s.trimmed().toLower()).hasMatch();
}

QString readSys(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(f.readAll()).trimmed();
}

QString permanentMacOf(const QString &iface)
{
    const QString ethtool = findTool(QStringLiteral("ethtool"));
    if (!ethtool.isEmpty()) {
        const ProcResult r = runProc(ethtool, {QStringLiteral("-P"), iface}, 3000);
        const int idx = r.out.indexOf(QLatin1String("Permanent address:"));
        if (r.ok() && idx >= 0) {
            const QString mac = r.out.mid(idx + 18).trimmed().toLower();
            if (isMac(mac))
                return mac;
        }
    }
    return readSys(QStringLiteral("/sys/class/net/%1/address").arg(iface)).toLower();
}

struct Target
{
    QString iface;
    QString usbPath;
    QString permMac;
};

bool resolveTarget(const QJsonObject &p, Target *t, QString *err)
{
    const QString usbPath = p.value(QStringLiteral("usb_path")).toString();
    const QString permMac = p.value(QStringLiteral("perm_mac")).toString().trimmed().toLower();
    if (usbPath.isEmpty() || !isMac(permMac)) {
        *err = QStringLiteral("usb_path and a valid perm_mac are required");
        return false;
    }

    const QDir net(QStringLiteral("/sys/class/net"));
    const QStringList ifaces =
        net.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &iface : ifaces) {
        const QString devLink = QStringLiteral("/sys/class/net/%1/device").arg(iface);
        if (!QFileInfo::exists(devLink))
            continue;
        if (!QFileInfo::exists(QStringLiteral("/sys/class/net/%1/phy80211").arg(iface)))
            continue;
        const QString usbDir =
            QFileInfo(QFileInfo(devLink).canonicalFilePath()).absolutePath();
        if (QFileInfo(usbDir).fileName() != usbPath)
            continue;
        if (permanentMacOf(iface) != permMac)
            continue;
        t->iface = iface;
        t->usbPath = usbPath;
        t->permMac = permMac;
        g_usbPath = usbPath;
        return true;
    }
    *err = QStringLiteral("adapter %1 (%2) is not present").arg(usbPath, permMac);
    return false;
}

bool requireScope(const QString &bssid, QString *err)
{
    if (!isMac(bssid)) {
        *err = QStringLiteral("target is not a MAC address");
        return false;
    }
    Scope scope = Scope::load(kScopePath);
    if (scope.isEmpty()) {
        *err = QStringLiteral("scope is empty — add the target to %1 first").arg(kScopePath);
        return false;
    }
    if (!scope.contains(bssid)) {
        *err = QStringLiteral("%1 is not in %2").arg(bssid, kScopePath);
        return false;
    }
    return true;
}

int exec(const QString &program, const QStringList &args, int timeoutMs = 20000)
{
    if (program.isEmpty())
        return -1;
    g_reply.argv = QStringList{program} + args;
    const ProcResult r = runProc(program, args, timeoutMs);
    g_reply.out = r.out;
    g_reply.err = r.err;
    if (r.timedOut)
        g_reply.error = QStringLiteral("timed out after %1 ms").arg(timeoutMs);
    return r.exit;
}

bool ok0(const QString &program, const QStringList &args, int timeoutMs = 20000)
{
    return exec(program, args, timeoutMs) == 0;
}

void chownToCaller(const QString &path)
{
    const QByteArray uidStr = qgetenv("PKEXEC_UID");
    if (uidStr.isEmpty())
        return;
    bool ok = false;
    const uid_t uid = static_cast<uid_t>(uidStr.toUInt(&ok));
    if (!ok)
        return;
    if (::chown(path.toLocal8Bit().constData(), uid, static_cast<gid_t>(-1)) != 0) {

    }
}

QString timestamp()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
}

QString pidFile(const QString &usbPath, const QString &kind)
{
    return QStringLiteral("%1/%2-%3.pid").arg(kRunDir, usbPath, kind);
}

qint64 readPid(const QString &path)
{
    const QString s = readSys(path);
    bool ok = false;
    const qint64 pid = s.toLongLong(&ok);
    return ok ? pid : 0;
}

bool alive(qint64 pid)
{
    return pid > 0 && ::kill(static_cast<pid_t>(pid), 0) == 0;
}

void stopPid(const QString &path)
{
    const qint64 pid = readPid(path);
    if (!alive(pid)) {
        QFile::remove(path);
        return;
    }
    ::kill(static_cast<pid_t>(pid), SIGINT);
    for (int i = 0; i < 30; ++i) {
        if (!alive(pid))
            break;
        ::usleep(100 * 1000);
    }
    if (alive(pid))
        ::kill(static_cast<pid_t>(pid), SIGKILL);
    QFile::remove(path);
}

void actProbe(const QJsonObject &)
{
    QJsonObject tools;
    for (const QString &name : {QStringLiteral("iw"), QStringLiteral("ip"),
                                QStringLiteral("ethtool"), QStringLiteral("airodump-ng"),
                                QStringLiteral("aireplay-ng"), QStringLiteral("hostapd"),
                                QStringLiteral("dnsmasq"), QStringLiteral("hcxdumptool"),
                                QStringLiteral("hcxpcapngtool"), QStringLiteral("mdk4"),
                                QStringLiteral("tshark"), QStringLiteral("tcpdump")}) {
        tools[name] = !findTool(name).isEmpty();
    }
    g_reply.data[QStringLiteral("euid")] = static_cast<int>(::geteuid());
    g_reply.data[QStringLiteral("version")] = QStringLiteral(WL_VERSION);
    g_reply.data[QStringLiteral("tools")] = tools;
    g_reply.data[QStringLiteral("scope_path")] = kScopePath;
    g_reply.data[QStringLiteral("capture_dir")] = kCaptureDir;
    g_reply.ok = true;
}

void actRadioSetLink(const QJsonObject &p)
{
    Target t;
    QString err;
    if (!resolveTarget(p, &t, &err))
        refuse(err);
    g_adapter = t.usbPath;
    const bool up = p.value(QStringLiteral("up")).toBool(true);
    const QString ip = findTool(QStringLiteral("ip"));
    if (!ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface,
                  up ? QStringLiteral("up") : QStringLiteral("down")}))
        refuse(QStringLiteral("ip link set failed"));
    g_reply.ok = true;
}

void actRadioSetType(const QJsonObject &p)
{
    Target t;
    QString err;
    if (!resolveTarget(p, &t, &err))
        refuse(err);
    g_adapter = t.usbPath;

    const QString type = p.value(QStringLiteral("type")).toString();
    static const QStringList allowed{QStringLiteral("managed"), QStringLiteral("monitor"),
                                     QStringLiteral("__ap"), QStringLiteral("ibss")};
    if (!allowed.contains(type))
        refuse(QStringLiteral("unsupported interface type '%1'").arg(type));

    const QString ip = findTool(QStringLiteral("ip"));
    const QString iw = findTool(QStringLiteral("iw"));

    ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface, QStringLiteral("down")});
    if (!ok0(iw, {QStringLiteral("dev"), t.iface, QStringLiteral("set"),
                  QStringLiteral("type"), type})) {
        ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface, QStringLiteral("up")});
        refuse(QStringLiteral("iw set type %1 failed").arg(type));
    }
    ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface, QStringLiteral("up")});
    g_reply.ok = true;
    g_reply.data[QStringLiteral("type")] = type;
    g_reply.data[QStringLiteral("iface")] = t.iface;
}

void actRadioSetChannel(const QJsonObject &p)
{
    Target t;
    QString err;
    if (!resolveTarget(p, &t, &err))
        refuse(err);
    g_adapter = t.usbPath;

    const int ch = p.value(QStringLiteral("channel")).toInt();
    if (ch < 1 || ch > 14)
        refuse(QStringLiteral("channel %1 out of range 1-14").arg(ch));

    QStringList args{QStringLiteral("dev"), t.iface, QStringLiteral("set"),
                     QStringLiteral("channel"), QString::number(ch)};
    const QString width = p.value(QStringLiteral("width")).toString();
    if (width == QLatin1String("HT40+"))
        args << QStringLiteral("HT40+");
    else if (width == QLatin1String("HT40-"))
        args << QStringLiteral("HT40-");
    else if (width == QLatin1String("HT20"))
        args << QStringLiteral("HT20");

    const QString iw = findTool(QStringLiteral("iw"));
    if (!ok0(iw, args))
        refuse(QStringLiteral("iw set channel %1 failed").arg(ch));
    g_reply.ok = true;
    g_reply.data[QStringLiteral("channel")] = ch;
}

void actRadioSetTxPower(const QJsonObject &p)
{
    Target t;
    QString err;
    if (!resolveTarget(p, &t, &err))
        refuse(err);
    g_adapter = t.usbPath;

    const int dbm = p.value(QStringLiteral("dbm")).toInt();
    if (dbm < 0 || dbm > 30)
        refuse(QStringLiteral("tx power %1 dBm out of range").arg(dbm));

    const QString iw = findTool(QStringLiteral("iw"));
    if (!ok0(iw, {QStringLiteral("dev"), t.iface, QStringLiteral("set"),
                  QStringLiteral("txpower"), QStringLiteral("fixed"),
                  QString::number(dbm * 100)}))
        refuse(QStringLiteral("iw set txpower failed"));
    g_reply.ok = true;
}

void actRadioSetMac(const QJsonObject &p)
{
    Target t;
    QString err;
    if (!resolveTarget(p, &t, &err))
        refuse(err);
    g_adapter = t.usbPath;

    QString mac = p.value(QStringLiteral("mac")).toString().trimmed().toLower();
    if (mac.isEmpty())
        mac = t.permMac;
    if (!isMac(mac))
        refuse(QStringLiteral("invalid MAC address"));

    const QString ip = findTool(QStringLiteral("ip"));
    ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface, QStringLiteral("down")});
    const bool ok = ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface,
                             QStringLiteral("address"), mac});
    ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface, QStringLiteral("up")});
    if (!ok)
        refuse(QStringLiteral("could not set MAC %1").arg(mac));
    g_reply.ok = true;
    g_reply.data[QStringLiteral("mac")] = mac;
}

void actRadioSetRegDomain(const QJsonObject &p)
{
    const QString cc = p.value(QStringLiteral("country")).toString().trimmed().toUpper();
    static const QRegularExpression re(QStringLiteral(R"(^([A-Z]{2}|00)$)"));
    if (!re.match(cc).hasMatch())
        refuse(QStringLiteral("invalid regulatory domain"));
    g_risk = QStringLiteral("C");
    const QString iw = findTool(QStringLiteral("iw"));
    if (!ok0(iw, {QStringLiteral("reg"), QStringLiteral("set"), cc}))
        refuse(QStringLiteral("iw reg set %1 failed").arg(cc));
    g_reply.ok = true;
}

void actRadioPowerSave(const QJsonObject &p)
{
    Target t;
    QString err;
    if (!resolveTarget(p, &t, &err))
        refuse(err);
    g_adapter = t.usbPath;
    const bool on = p.value(QStringLiteral("on")).toBool(false);
    const QString iw = findTool(QStringLiteral("iw"));
    if (!ok0(iw, {QStringLiteral("dev"), t.iface, QStringLiteral("set"),
                  QStringLiteral("power_save"), on ? QStringLiteral("on")
                                                   : QStringLiteral("off")}))
        refuse(QStringLiteral("could not change power save"));
    g_reply.ok = true;
}

void actScan(const QJsonObject &p)
{
    Target t;
    QString err;
    if (!resolveTarget(p, &t, &err))
        refuse(err);
    g_adapter = t.usbPath;
    g_risk = QStringLiteral("R");

    const bool passive = p.value(QStringLiteral("passive")).toBool(false);
    QStringList args{QStringLiteral("dev"), t.iface, QStringLiteral("scan")};
    if (passive)
        args << QStringLiteral("passive");

    const QString iw = findTool(QStringLiteral("iw"));
    const int code = exec(iw, args, 45000);
    if (code != 0)
        refuse(QStringLiteral("scan failed: %1").arg(g_reply.err.trimmed()));
    g_reply.ok = true;
    g_reply.data[QStringLiteral("iface")] = t.iface;
}

void actCaptureStart(const QJsonObject &p)
{
    Target t;
    QString err;
    if (!resolveTarget(p, &t, &err))
        refuse(err);
    g_adapter = t.usbPath;
    g_risk = QStringLiteral("R");

    QDir().mkpath(kCaptureDir);
    chownToCaller(kCaptureDir);

    const QString mode = p.value(QStringLiteral("mode")).toString(QStringLiteral("airodump"));
    const QString channel = p.value(QStringLiteral("channel")).toString(QStringLiteral("6"));
    const QString bpf = p.value(QStringLiteral("bpf")).toString();
    const QString stamp = timestamp();
    const QString base = QStringLiteral("%1/%2-%3").arg(kCaptureDir, stamp, t.usbPath);

    QString program;
    QStringList args;
    QString pidKind = QStringLiteral("capture");
    QString outPath;

    if (mode == QLatin1String("airodump")) {
        program = findTool(QStringLiteral("airodump-ng"));
        if (program.isEmpty())
            refuse(QStringLiteral("airodump-ng not installed"));
        args << QStringLiteral("-i") << t.iface;
        if (!channel.isEmpty())
            args << QStringLiteral("-c") << channel;
        args << QStringLiteral("-w") << base
             << QStringLiteral("--output-format") << QStringLiteral("pcap,csv")
             << QStringLiteral("--write-interval") << QStringLiteral("1");
        outPath = base + QStringLiteral("-01.pcap");
    } else if (mode == QLatin1String("raw")) {
        program = findTool(QStringLiteral("tshark"));
        outPath = base + QStringLiteral(".pcap");
        if (!program.isEmpty()) {
            args << QStringLiteral("-i") << t.iface
                 << QStringLiteral("-w") << outPath
                 << QStringLiteral("-q");
            if (!bpf.isEmpty())
                args << QStringLiteral("-f") << bpf;
        } else {
            program = findTool(QStringLiteral("tcpdump"));
            if (program.isEmpty())
                refuse(QStringLiteral("neither tshark nor tcpdump is installed"));
            args << QStringLiteral("-i") << t.iface
                 << QStringLiteral("-w") << outPath
                 << QStringLiteral("-U");
            if (!bpf.isEmpty())
                args << bpf.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        }
    } else if (mode == QLatin1String("pmkid")) {
        program = findTool(QStringLiteral("hcxdumptool"));
        if (program.isEmpty())
            refuse(QStringLiteral("hcxdumptool not installed"));
        outPath = base + QStringLiteral(".pcapng");
        args << QStringLiteral("-i") << t.iface
             << QStringLiteral("-o") << outPath
             << QStringLiteral("--enable_status=1");
        g_risk = QStringLiteral("T");
    } else {
        refuse(QStringLiteral("unknown capture mode '%1'").arg(mode));
    }

    const QString pidPath = pidFile(t.usbPath, pidKind);
    if (alive(readPid(pidPath)))
        refuse(QStringLiteral("a capture is already running on %1").arg(t.iface));

    QDir().mkpath(kRunDir);
    const QString logPath = QStringLiteral("%1/%2-%3.log").arg(kRunDir, t.usbPath, pidKind);

    QProcess proc;
    proc.setProgram(program);
    proc.setArguments(args);
    proc.setWorkingDirectory(kCaptureDir);
    proc.setStandardOutputFile(logPath, QIODevice::Append);
    proc.setStandardErrorFile(logPath, QIODevice::Append);
    qint64 pid = 0;
    g_reply.argv = QStringList{program} + args;
    if (!proc.startDetached(&pid))
        refuse(QStringLiteral("could not start %1").arg(program));

    QFile pf(pidPath);
    if (pf.open(QIODevice::WriteOnly | QIODevice::Text)) {
        pf.write(QByteArray::number(pid));
        pf.write("\n");
    }

    g_reply.ok = true;
    g_reply.data[QStringLiteral("pid")] = static_cast<double>(pid);
    g_reply.data[QStringLiteral("path")] = outPath;
    g_reply.data[QStringLiteral("mode")] = mode;
    g_reply.data[QStringLiteral("log")] = logPath;
}

void actCaptureStop(const QJsonObject &p)
{
    const QString usbPath = p.value(QStringLiteral("usb_path")).toString();
    if (usbPath.isEmpty())
        refuse(QStringLiteral("usb_path is required"));
    g_usbPath = usbPath;

    const QString pidPath = pidFile(usbPath, QStringLiteral("capture"));
    const qint64 pid = readPid(pidPath);
    if (!alive(pid)) {
        QFile::remove(pidPath);
        g_reply.ok = true;
        g_reply.data[QStringLiteral("running")] = false;
        return;
    }
    stopPid(pidPath);

    QDir dir(kCaptureDir);
    const QFileInfoList files = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
    for (const QFileInfo &fi : files)
        chownToCaller(fi.absoluteFilePath());

    g_reply.ok = true;
    g_reply.data[QStringLiteral("running")] = false;
}

void actCaptureStatus(const QJsonObject &p)
{
    const QString usbPath = p.value(QStringLiteral("usb_path")).toString();
    if (usbPath.isEmpty())
        refuse(QStringLiteral("usb_path is required"));

    const QString pidPath = pidFile(usbPath, QStringLiteral("capture"));
    const qint64 pid = readPid(pidPath);
    const bool running = alive(pid);

    qint64 bytes = 0;
    QString path;
    QDir dir(kCaptureDir);
    const QFileInfoList files =
        dir.entryInfoList({QStringLiteral("*.pcap"), QStringLiteral("*.pcapng"),
                           QStringLiteral("*.cap")},
                          QDir::Files, QDir::Time);
    for (const QFileInfo &fi : files) {
        if (fi.fileName().contains(usbPath)) {
            path = fi.absoluteFilePath();
            bytes = fi.size();
            break;
        }
    }

    g_reply.ok = true;
    g_reply.data[QStringLiteral("running")] = running;
    g_reply.data[QStringLiteral("pid")] = static_cast<double>(pid);
    g_reply.data[QStringLiteral("bytes")] = static_cast<double>(bytes);
    g_reply.data[QStringLiteral("path")] = path;
}

QStringList injectArgv(const QString &action, const QString &iface,
                       const QJsonObject &p, QString *err)
{
    const QString target = p.value(QStringLiteral("target")).toString().trimmed().toLower();
    const QString client = p.value(QStringLiteral("client")).toString().trimmed().toLower();
    const int count = qBound(1, p.value(QStringLiteral("count")).toInt(5), 1000);
    const int reason = qBound(1, p.value(QStringLiteral("reason")).toInt(7), 65);
    const QString ssid = p.value(QStringLiteral("ssid")).toString();
    const QString src = p.value(QStringLiteral("src")).toString().trimmed().toLower();
    const int channel = p.value(QStringLiteral("channel")).toInt(6);

    const QString aireplay = findTool(QStringLiteral("aireplay-ng"));
    const QString mdk = findTool(QStringLiteral("mdk4"));

    if (action == QLatin1String("selftest")) {
        if (aireplay.isEmpty())
            *err = QStringLiteral("aireplay-ng not installed");
        return {aireplay, QStringLiteral("--test"), iface};
    }
    if (action == QLatin1String("deauth")) {
        QStringList a{aireplay, QStringLiteral("--deauth"), QString::number(count),
                      QStringLiteral("-a"), target};
        if (isMac(client) && client != QLatin1String("ff:ff:ff:ff:ff:ff"))
            a << QStringLiteral("-c") << client;
        a << iface;
        return a;
    }
    if (action == QLatin1String("disassoc")) {
        return {aireplay, QStringLiteral("--deauth"), QString::number(count),
                QStringLiteral("-a"), target, QStringLiteral("--reason"),
                QString::number(reason), iface};
    }
    if (action == QLatin1String("fakeauth")) {
        return {aireplay, QStringLiteral("--fakeauth"), QString::number(count),
                QStringLiteral("-a"), target, QStringLiteral("-e"), ssid, iface};
    }
    if (action == QLatin1String("arpreplay")) {
        return {aireplay, QStringLiteral("--arpreplay"), QStringLiteral("-b"), target,
                QStringLiteral("-h"), src, iface};
    }
    if (action == QLatin1String("beaconflood")) {
        return {mdk, iface, QStringLiteral("b"), QStringLiteral("-n"), ssid,
                QStringLiteral("-c"), QString::number(channel)};
    }
    if (action == QLatin1String("probeflood")) {
        return {mdk, iface, QStringLiteral("p"), QStringLiteral("-t"), target};
    }
    if (action == QLatin1String("authdos")) {
        return {mdk, iface, QStringLiteral("a"), QStringLiteral("-a"), target};
    }
    if (action == QLatin1String("eapolflood")) {
        return {mdk, iface, QStringLiteral("e"), QStringLiteral("-t"), target};
    }

    *err = QStringLiteral("unknown inject action '%1'").arg(action);
    return {};
}

void actInject(const QJsonObject &p)
{
    Target t;
    QString err;
    if (!resolveTarget(p, &t, &err))
        refuse(err);
    g_adapter = t.usbPath;
    g_risk = QStringLiteral("T");

    const QString action = p.value(QStringLiteral("action")).toString();
    const QString target = p.value(QStringLiteral("target")).toString().trimmed().toLower();
    g_target = target;

    if (action.isEmpty())
        refuse(QStringLiteral("action is required"));

    if (action != QLatin1String("selftest")) {
        if (!requireScope(target, &err))
            refuse(err, QStringLiteral("denied"));
    } else {
        Scope scope = Scope::load(kScopePath);
        if (scope.isEmpty())
            refuse(QStringLiteral("scope is empty — add a target to %1 first").arg(kScopePath),
                   QStringLiteral("denied"));
    }

    QString buildErr;
    const QStringList argv = injectArgv(action, t.iface, p, &buildErr);
    if (!buildErr.isEmpty())
        refuse(buildErr);
    if (argv.isEmpty() || argv.first().isEmpty())
        refuse(QStringLiteral("required tool is not installed"));

    const int timeoutMs = qBound(1000, p.value(QStringLiteral("timeout_ms")).toInt(30000), 600000);
    g_reply.argv = argv;
    const ProcResult r = runProc(argv.first(), argv.mid(1), timeoutMs);
    g_reply.out = r.out;
    g_reply.err = r.err;
    g_reply.exit = r.exit;

    const bool flood = action.endsWith(QLatin1String("flood")) || action == QLatin1String("authdos");
    if (r.timedOut && flood) {
        g_reply.ok = true;
        g_note = QStringLiteral("stopped by timeout (expected for a flood)");
    } else if (r.exit == 0) {
        g_reply.ok = true;
    } else {
        g_reply.ok = false;
        g_reply.error = r.timedOut ? QStringLiteral("timed out") : QStringLiteral("tool exited %1").arg(r.exit);
    }
}

void actApStart(const QJsonObject &p)
{
    Target t;
    QString err;
    if (!resolveTarget(p, &t, &err))
        refuse(err);
    g_adapter = t.usbPath;
    g_risk = QStringLiteral("T");

    const QString ssid = p.value(QStringLiteral("ssid")).toString();
    const QString passphrase = p.value(QStringLiteral("passphrase")).toString();
    const int channel = p.value(QStringLiteral("channel")).toInt(6);
    const QString width = p.value(QStringLiteral("width")).toString(QStringLiteral("HT20"));
    const QString country = p.value(QStringLiteral("country")).toString();
    const bool hidden = p.value(QStringLiteral("hidden")).toBool(false);

    if (ssid.isEmpty() || ssid.size() > 32)
        refuse(QStringLiteral("SSID must be 1-32 characters"));
    for (const QChar c : ssid) {
        if (c.unicode() < 0x20)
            refuse(QStringLiteral("SSID contains control characters"));
    }
    if (channel < 1 || channel > 14)
        refuse(QStringLiteral("channel out of range"));
    if (!passphrase.isEmpty() && (passphrase.size() < 8 || passphrase.size() > 63))
        refuse(QStringLiteral("passphrase must be 8-63 characters"));

    QString conf;
    conf += QStringLiteral("interface=%1\n").arg(t.iface);
    conf += QStringLiteral("driver=nl80211\n");
    conf += QStringLiteral("ssid=%1\n").arg(ssid);
    if (!country.isEmpty())
        conf += QStringLiteral("country_code=%1\n").arg(country);
    conf += QStringLiteral("hw_mode=g\n");
    conf += QStringLiteral("channel=%1\n").arg(channel);
    conf += QStringLiteral("ieee80211n=1\n");
    conf += QStringLiteral("ht_capab=%1\n")
                .arg(width == QLatin1String("HT40+") ? QStringLiteral("[HT40+][SHORT-GI-20]")
                     : width == QLatin1String("HT40-") ? QStringLiteral("[HT40-][SHORT-GI-20]")
                                                       : QStringLiteral("[SHORT-GI-20]"));
    conf += QStringLiteral("ignore_broadcast_ssid=%1\n").arg(hidden ? 1 : 0);
    conf += QStringLiteral("wmm_enabled=1\n");
    conf += QStringLiteral("auth_algs=1\n");
    if (passphrase.isEmpty()) {
        conf += QStringLiteral("wpa=0\n");
    } else {
        conf += QStringLiteral("wpa=2\n");
        conf += QStringLiteral("wpa_key_mgmt=WPA-PSK\n");
        conf += QStringLiteral("rsn_pairwise=CCMP\n");
        conf += QStringLiteral("wpa_passphrase=%1\n").arg(passphrase);
    }

    QDir().mkpath(kRunDir);
    const QString confPath = QStringLiteral("%1/hostapd-%2.conf").arg(kRunDir, t.usbPath);
    {
        QSaveFile f(confPath);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
            refuse(QStringLiteral("cannot write %1").arg(confPath));
        f.write(conf.toUtf8());
        if (!f.commit())
            refuse(QStringLiteral("cannot commit %1").arg(confPath));
    }

    const QString ip = findTool(QStringLiteral("ip"));
    const QString iw = findTool(QStringLiteral("iw"));
    ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface, QStringLiteral("down")});
    if (!ok0(iw, {QStringLiteral("dev"), t.iface, QStringLiteral("set"),
                  QStringLiteral("type"), QStringLiteral("__ap")})) {
        ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface, QStringLiteral("up")});
        refuse(QStringLiteral("could not switch %1 to AP mode").arg(t.iface));
    }
    ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface, QStringLiteral("up")});
    ok0(ip, {QStringLiteral("addr"), QStringLiteral("flush"), QStringLiteral("dev"), t.iface});
    ok0(ip, {QStringLiteral("addr"), QStringLiteral("add"),
             QStringLiteral("10.10.10.1/24"), QStringLiteral("dev"), t.iface});

    const QString hostapd = findTool(QStringLiteral("hostapd"));
    if (hostapd.isEmpty())
        refuse(QStringLiteral("hostapd not installed"));
    const QString hapdPid = pidFile(t.usbPath, QStringLiteral("hostapd"));
    g_reply.argv = {hostapd, QStringLiteral("-B"), QStringLiteral("-P"), hapdPid, confPath};
    const ProcResult hr = runProc(hostapd, {QStringLiteral("-B"), QStringLiteral("-P"),
                                            hapdPid, confPath}, 15000);
    g_reply.out = hr.out;
    g_reply.err = hr.err;
    if (hr.exit != 0) {
        g_reply.ok = false;
        g_reply.error = QStringLiteral("hostapd failed: %1").arg(hr.err.trimmed());
        g_reply.data[QStringLiteral("config")] = conf;
        finish();
    }

    const QString dnsmasq = findTool(QStringLiteral("dnsmasq"));
    if (!dnsmasq.isEmpty()) {
        const QString dnsConf = QStringLiteral("%1/dnsmasq-%2.conf").arg(kRunDir, t.usbPath);
        QString dc;
        dc += QStringLiteral("interface=%1\n").arg(t.iface);
        dc += QStringLiteral("bind-interfaces\n");
        dc += QStringLiteral("dhcp-range=10.10.10.10,10.10.10.100,12h\n");
        dc += QStringLiteral("dhcp-option=3\n");
        dc += QStringLiteral("dhcp-option=6\n");
        dc += QStringLiteral("log-dhcp\n");
        {
            QSaveFile f(dnsConf);
            if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                f.write(dc.toUtf8());
                f.commit();
            }
        }
        const QString dnsPid = pidFile(t.usbPath, QStringLiteral("dnsmasq"));
        runProc(dnsmasq, {QStringLiteral("--conf-file=%1").arg(dnsConf),
                          QStringLiteral("--pid-file=%1").arg(dnsPid),
                          QStringLiteral("--port=0")}, 8000);
    }

    g_reply.ok = true;
    g_reply.data[QStringLiteral("config")] = conf;
    g_reply.data[QStringLiteral("iface")] = t.iface;
    g_reply.data[QStringLiteral("ssid")] = ssid;
}

void actApStop(const QJsonObject &p)
{
    const QString usbPath = p.value(QStringLiteral("usb_path")).toString();
    if (usbPath.isEmpty())
        refuse(QStringLiteral("usb_path is required"));
    g_usbPath = usbPath;

    stopPid(pidFile(usbPath, QStringLiteral("hostapd")));
    stopPid(pidFile(usbPath, QStringLiteral("dnsmasq")));

    QJsonObject probe = p;
    Target t;
    QString err;
    if (resolveTarget(p, &t, &err)) {
        const QString ip = findTool(QStringLiteral("ip"));
        const QString iw = findTool(QStringLiteral("iw"));
        ok0(ip, {QStringLiteral("addr"), QStringLiteral("flush"),
                 QStringLiteral("dev"), t.iface});
        ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface, QStringLiteral("down")});
        ok0(iw, {QStringLiteral("dev"), t.iface, QStringLiteral("set"),
                 QStringLiteral("type"), QStringLiteral("managed")});
        ok0(ip, {QStringLiteral("link"), QStringLiteral("set"), t.iface, QStringLiteral("up")});
    }

    g_reply.ok = true;
    g_reply.data[QStringLiteral("running")] = false;
}

void actApStatus(const QJsonObject &p)
{
    const QString usbPath = p.value(QStringLiteral("usb_path")).toString();
    const qint64 pid = readPid(pidFile(usbPath, QStringLiteral("hostapd")));
    g_reply.ok = true;
    g_reply.data[QStringLiteral("running")] = alive(pid);
    g_reply.data[QStringLiteral("pid")] = static_cast<double>(pid);
}

void actScopeInstall(const QJsonObject &p)
{
    const QString path = p.value(QStringLiteral("path")).toString();
    if (path.isEmpty() || !QFileInfo::exists(path))
        refuse(QStringLiteral("scope file not found"));

    Scope s = Scope::load(path);
    if (s.isEmpty())
        refuse(QStringLiteral("scope file has no valid entries"));

    QDir().mkpath(QStringLiteral("/etc/warlab"));
    QFile src(path);
    if (!src.open(QIODevice::ReadOnly | QIODevice::Text))
        refuse(QStringLiteral("cannot read %1").arg(path));
    const QByteArray bytes = src.readAll();

    QSaveFile dst(kScopePath);
    if (!dst.open(QIODevice::WriteOnly | QIODevice::Text))
        refuse(QStringLiteral("cannot write %1").arg(kScopePath));
    dst.write(bytes);
    if (!dst.commit())
        refuse(QStringLiteral("cannot commit %1").arg(kScopePath));

    g_reply.ok = true;
    g_reply.data[QStringLiteral("entries")] = s.entries.size();
    g_reply.data[QStringLiteral("path")] = kScopePath;
}

void actAuditTail(const QJsonObject &p)
{
    const int n = qBound(1, p.value(QStringLiteral("lines")).toInt(200), 5000);
    AuditLog log(kAuditPath);
    QJsonArray arr;
    for (const AuditRecord &r : log.tail(n))
        arr.append(r.toJson());
    g_reply.ok = true;
    g_reply.data[QStringLiteral("records")] = arr;
    g_reply.data[QStringLiteral("path")] = kAuditPath;
}

void brokerWrite(const QByteArray &line)
{
    std::fwrite(line.constData(), 1, static_cast<size_t>(line.size()), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
}

int runServe()
{
    const QByteArray self = QCoreApplication::applicationFilePath().toLocal8Bit();
    ::signal(SIGPIPE, SIG_IGN);

    std::string inbuf;
    std::deque<std::string> pending;

    pid_t childPid = -1;
    int childOut = -1;
    QByteArray childBuf;
    bool childStopping = false;
    int stopPhase = 0;
    qint64 stopAtMs = 0;

    auto startAction = [&](const std::string &lineStr) -> bool {
        const QByteArray reqBytes(lineStr.data(), static_cast<int>(lineStr.size()));
        QJsonParseError pe{};
        const QJsonDocument doc = QJsonDocument::fromJson(reqBytes, &pe);
        if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
            brokerWrite(R"({"ok":false,"error":"broker: malformed request"})");
            return false;
        }
        const QJsonObject req = doc.object();
        const QString action = req.value(QStringLiteral("action")).toString();
        const QJsonObject params = req.value(QStringLiteral("params")).toObject();

        std::vector<QByteArray> store;
        store.push_back(self);
        store.push_back(action.toUtf8());
        if (!params.isEmpty())
            store.push_back(QJsonDocument(params).toJson(QJsonDocument::Compact));
        std::vector<char *> argv;
        argv.reserve(store.size() + 1);
        for (QByteArray &a : store)
            argv.push_back(a.data());
        argv.push_back(nullptr);

        int fds[2];
        if (::pipe(fds) != 0) {
            brokerWrite(R"({"ok":false,"error":"broker: pipe failed"})");
            return false;
        }

        const pid_t pid = ::fork();
        if (pid < 0) {
            ::close(fds[0]);
            ::close(fds[1]);
            brokerWrite(R"({"ok":false,"error":"broker: fork failed"})");
            return false;
        }
        if (pid == 0) {
            ::setpgid(0, 0);
            ::close(fds[0]);
            const int devnull = ::open("/dev/null", O_RDONLY);
            if (devnull >= 0) {
                ::dup2(devnull, STDIN_FILENO);
                ::close(devnull);
            }
            ::dup2(fds[1], STDOUT_FILENO);
            ::close(fds[1]);
            ::execv(self.constData(), argv.data());
            ::_exit(127);
        }

        ::setpgid(pid, pid);
        ::close(fds[1]);
        childPid = pid;
        childOut = fds[0];
        childBuf.clear();
        childStopping = false;
        stopPhase = 0;
        return true;
    };

    auto finishChild = [&]() {
        int status = 0;
        ::waitpid(childPid, &status, 0);
        ::close(childOut);
        QByteArray reply = childStopping ? QByteArray(R"({"ok":false,"error":"stopped"})")
                                         : childBuf.trimmed();
        if (reply.isEmpty())
            reply = R"({"ok":false,"error":"broker: action produced no output"})";
        brokerWrite(reply);
        childPid = -1;
        childOut = -1;
        childBuf.clear();
        childStopping = false;
        stopPhase = 0;
        while (!pending.empty()) {
            const std::string next = pending.front();
            pending.pop_front();
            if (startAction(next))
                break;
        }
    };

    auto handleLine = [&](const std::string &lineStr) {
        if (lineStr.empty())
            return;
        const QByteArray reqBytes(lineStr.data(), static_cast<int>(lineStr.size()));
        QJsonParseError pe{};
        const QJsonDocument doc = QJsonDocument::fromJson(reqBytes, &pe);
        const QJsonObject req =
            (pe.error == QJsonParseError::NoError && doc.isObject()) ? doc.object() : QJsonObject();
        const QString action = req.value(QStringLiteral("action")).toString();

        if (action == QLatin1String("ping")) {
            brokerWrite(R"({"ok":true,"pong":true})");
            return;
        }
        if (action == QLatin1String("stop")) {
            if (childPid > 0 && !childStopping) {
                childStopping = true;
                stopPhase = 1;
                stopAtMs = QDateTime::currentMSecsSinceEpoch();
                ::kill(-childPid, SIGINT);
            }
            return;
        }
        if (childPid > 0)
            pending.push_back(lineStr);
        else
            startAction(lineStr);
    };

    for (;;) {
        struct pollfd fds[2];
        int nf = 0;
        fds[nf] = {0, POLLIN, 0};
        const int si = nf;
        ++nf;
        int ci = -1;
        if (childOut >= 0) {
            fds[nf] = {childOut, POLLIN, 0};
            ci = nf;
            ++nf;
        }

        const int pr = ::poll(fds, nf, childStopping ? 300 : -1);
        if (pr < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (pr == 0) {
            if (childStopping && childPid > 0) {
                const qint64 now = QDateTime::currentMSecsSinceEpoch();
                if (stopPhase == 1 && now - stopAtMs > 1500) {
                    ::kill(-childPid, SIGTERM);
                    stopPhase = 2;
                } else if (stopPhase == 2 && now - stopAtMs > 3000) {
                    ::kill(-childPid, SIGKILL);
                    stopPhase = 3;
                }
            }
            continue;
        }

        if (fds[si].revents & (POLLIN | POLLHUP)) {
            char tmp[4096];
            const ssize_t n = ::read(STDIN_FILENO, tmp, sizeof(tmp));
            if (n > 0) {
                inbuf.append(tmp, static_cast<size_t>(n));
                size_t pos;
                while ((pos = inbuf.find('\n')) != std::string::npos) {
                    const std::string one = inbuf.substr(0, pos);
                    inbuf.erase(0, pos + 1);
                    handleLine(one);
                }
            } else if (n == 0) {
                if (childPid > 0)
                    ::kill(-childPid, SIGINT);
                break;
            } else if (errno != EAGAIN && errno != EINTR) {
                break;
            }
        }

        if (ci >= 0 && (fds[ci].revents & (POLLIN | POLLHUP))) {
            char tmp[4096];
            const ssize_t n = ::read(childOut, tmp, sizeof(tmp));
            if (n > 0)
                childBuf.append(tmp, static_cast<int>(n));
            else if (n == 0)
                finishChild();
            else if (errno != EAGAIN && errno != EINTR)
                finishChild();
        }
    }

    if (childPid > 0) {
        int status = 0;
        ::waitpid(childPid, &status, 0);
    }
    return 0;
}

void usage()
{
    std::fprintf(stderr,
                 "warlab-helper %s\n"
                 "usage: warlab-helper <action> [json]\n"
                 "       warlab-helper --serve     (broker: one auth, JSON lines on stdio)\n\n"
                 "actions: probe radio.set_link radio.set_type radio.set_channel\n"
                 "         radio.set_txpower radio.set_mac radio.set_regdomain\n"
                 "         radio.power_save scan.run capture.start capture.stop\n"
                 "         capture.status inject.run ap.start ap.stop ap.status\n"
                 "         scope.install audit.tail\n",
                 WL_VERSION);
}

}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("warlab-helper"));

    if (argc < 2) {
        usage();
        return 2;
    }

    g_action = QString::fromLocal8Bit(argv[1]);
    if (g_action == QLatin1String("--help") || g_action == QLatin1String("help")) {
        usage();
        return 0;
    }
    if (g_action == QLatin1String("--serve"))
        return runServe();

    QJsonObject params;
    if (argc >= 3) {
        QJsonParseError pe{};
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray(argv[2]), &pe);
        if (pe.error != QJsonParseError::NoError) {
            g_reply.error = QStringLiteral("invalid JSON parameters: %1").arg(pe.errorString());
            finish();
        }
        params = doc.object();
    }

    g_usbPath = params.value(QStringLiteral("usb_path")).toString();
    g_target = params.value(QStringLiteral("target")).toString();

    if (g_action == QLatin1String("probe"))               actProbe(params);
    else if (g_action == QLatin1String("radio.set_link"))  actRadioSetLink(params);
    else if (g_action == QLatin1String("radio.set_type"))  actRadioSetType(params);
    else if (g_action == QLatin1String("radio.set_channel")) actRadioSetChannel(params);
    else if (g_action == QLatin1String("radio.set_txpower")) actRadioSetTxPower(params);
    else if (g_action == QLatin1String("radio.set_mac"))   actRadioSetMac(params);
    else if (g_action == QLatin1String("radio.set_regdomain")) actRadioSetRegDomain(params);
    else if (g_action == QLatin1String("radio.power_save")) actRadioPowerSave(params);
    else if (g_action == QLatin1String("scan.run"))        actScan(params);
    else if (g_action == QLatin1String("capture.start"))   actCaptureStart(params);
    else if (g_action == QLatin1String("capture.stop"))    actCaptureStop(params);
    else if (g_action == QLatin1String("capture.status"))  actCaptureStatus(params);
    else if (g_action == QLatin1String("inject.run"))      actInject(params);
    else if (g_action == QLatin1String("ap.start"))        actApStart(params);
    else if (g_action == QLatin1String("ap.stop"))         actApStop(params);
    else if (g_action == QLatin1String("ap.status"))       actApStatus(params);
    else if (g_action == QLatin1String("scope.install"))   actScopeInstall(params);
    else if (g_action == QLatin1String("audit.tail"))      actAuditTail(params);
    else
        refuse(QStringLiteral("unknown action '%1'").arg(g_action));

    finish();
}
