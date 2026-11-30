#include "core/DeckTelemetry.h"

#include <QStringList>

namespace wl {

QString DeckFrame::value(const QString &key, const QString &fallback) const
{
    return fields.value(key, fallback);
}

DeckFrame DeckTelemetry::parseLine(const QString &line)
{
    DeckFrame frame;
    const QStringList tokens = line.trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (tokens.size() < 2 || tokens.first() != QLatin1String("LXVEOS/1"))
        return frame;

    frame.type = tokens.at(1);
    for (int i = 2; i < tokens.size(); ++i) {
        const QString &token = tokens.at(i);
        const int eq = token.indexOf(QLatin1Char('='));
        if (eq <= 0)
            continue;
        frame.fields.insert(token.left(eq), token.mid(eq + 1));
    }
    frame.valid = true;
    return frame;
}

}
