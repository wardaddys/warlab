#pragma once

#include <QString>

namespace wl {

enum class ResultKind {
    Ok,
    Denied,
    Busy,
    Unsupported,
    Timeout,
    Failed
};

inline QString kindName(ResultKind k)
{
    switch (k) {
    case ResultKind::Ok:          return QStringLiteral("ok");
    case ResultKind::Denied:      return QStringLiteral("denied");
    case ResultKind::Busy:        return QStringLiteral("busy");
    case ResultKind::Unsupported: return QStringLiteral("unsupported");
    case ResultKind::Timeout:     return QStringLiteral("timeout");
    case ResultKind::Failed:      return QStringLiteral("failed");
    }
    return QStringLiteral("failed");
}

struct Result
{
    bool ok = false;
    int exitCode = -1;
    QString out;
    QString err;
    ResultKind kind = ResultKind::Failed;

    static Result success(QString out = QString())
    {
        Result r;
        r.ok = true;
        r.exitCode = 0;
        r.kind = ResultKind::Ok;
        r.out = std::move(out);
        return r;
    }

    static Result failure(ResultKind k, QString err, int code = -1)
    {
        Result r;
        r.ok = false;
        r.exitCode = code;
        r.kind = k;
        r.err = std::move(err);
        return r;
    }

    QString summary() const
    {
        if (ok)
            return QStringLiteral("ok");
        const QString detail = err.trimmed();
        return detail.isEmpty() ? kindName(kind)
                                : QStringLiteral("%1: %2").arg(kindName(kind), detail);
    }
};

}
