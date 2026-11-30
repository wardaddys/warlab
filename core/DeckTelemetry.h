#pragma once

#include <QHash>
#include <QString>

namespace wl {

struct DeckFrame
{
    QString type;
    QHash<QString, QString> fields;
    bool valid = false;

    QString value(const QString &key, const QString &fallback = QString()) const;
};

class DeckTelemetry
{
public:
    static DeckFrame parseLine(const QString &line);
};

}
