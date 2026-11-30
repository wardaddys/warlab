#pragma once

#include <QString>
#include <QStringList>

namespace wl {

struct ProcResult
{
    int exit = -1;
    QString out;
    QString err;
    bool timedOut = false;
    bool started = false;

    bool ok() const { return started && !timedOut && exit == 0; }
    QString message() const;
};

ProcResult runProc(const QString &program, const QStringList &args,
                   int timeoutMs = 5000);

QString findTool(const QString &name);

}
