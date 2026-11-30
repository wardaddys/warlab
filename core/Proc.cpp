#include "core/Proc.h"

#include <QFile>
#include <QProcess>
#include <QStandardPaths>

namespace wl {

QString ProcResult::message() const
{
    if (!started)
        return QStringLiteral("could not start process");
    if (timedOut)
        return QStringLiteral("timed out");
    const QString e = err.trimmed();
    return e.isEmpty() ? QStringLiteral("exit %1").arg(exit) : e;
}

ProcResult runProc(const QString &program, const QStringList &args, int timeoutMs)
{
    ProcResult r;
    QProcess p;
    p.setProgram(program);
    p.setArguments(args);
    p.setProcessChannelMode(QProcess::SeparateChannels);
    p.start();
    if (!p.waitForStarted(timeoutMs)) {
        r.err = QStringLiteral("cannot start %1").arg(program);
        return r;
    }
    r.started = true;

    if (!p.waitForFinished(timeoutMs)) {
        r.timedOut = true;
        p.kill();
        p.waitForFinished(1000);
        r.out = QString::fromUtf8(p.readAllStandardOutput());
        r.err = QString::fromUtf8(p.readAllStandardError());
        return r;
    }

    r.out = QString::fromUtf8(p.readAllStandardOutput());
    r.err = QString::fromUtf8(p.readAllStandardError());
    r.exit = p.exitStatus() == QProcess::NormalExit ? p.exitCode() : -1;
    return r;
}

QString findTool(const QString &name)
{
    static const QStringList extra{
        QStringLiteral("/usr/sbin"), QStringLiteral("/sbin"),
        QStringLiteral("/usr/bin"), QStringLiteral("/bin")
    };

    if (name.contains(QLatin1Char('/')))
        return QFile::exists(name) ? name : QString();

    const QString found = QStandardPaths::findExecutable(name, extra);
    return found;
}

}
