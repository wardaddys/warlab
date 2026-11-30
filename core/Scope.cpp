#include "core/Scope.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>

namespace wl {

QString Scope::normaliseBssid(const QString &bssid)
{
    return bssid.trimmed().toLower();
}

bool Scope::validBssid(const QString &bssid)
{
    static const QRegularExpression re(
        QStringLiteral(R"(^[0-9a-f]{2}(:[0-9a-f]{2}){5}$)"));
    return re.match(normaliseBssid(bssid)).hasMatch();
}

Scope Scope::load(const QString &path, QString *error)
{
    Scope s;
    QFile f(path);
    if (!f.exists())
        return s;
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (error)
            *error = QStringLiteral("cannot read %1").arg(path);
        return s;
    }

    QJsonParseError pe{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError) {
        if (error)
            *error = QStringLiteral("%1: %2").arg(path, pe.errorString());
        return s;
    }
    const QJsonArray arr = doc.object().value(QStringLiteral("entries")).toArray();
    for (const QJsonValue &v : arr) {
        const QJsonObject o = v.toObject();
        ScopeEntry e;
        e.label = o.value(QStringLiteral("label")).toString();
        e.bssid = normaliseBssid(o.value(QStringLiteral("bssid")).toString());
        e.notes = o.value(QStringLiteral("notes")).toString();
        if (validBssid(e.bssid))
            s.entries.push_back(e);
    }
    return s;
}

bool Scope::save(const QString &path, QString *error) const
{
    QJsonArray arr;
    for (const ScopeEntry &e : entries) {
        QJsonObject o;
        o[QStringLiteral("label")] = e.label;
        o[QStringLiteral("bssid")] = normaliseBssid(e.bssid);
        o[QStringLiteral("notes")] = e.notes;
        arr.append(o);
    }
    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("entries")] = arr;

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (error)
            *error = QStringLiteral("cannot write %1").arg(path);
        return false;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error)
            *error = QStringLiteral("cannot commit %1").arg(path);
        return false;
    }
    return true;
}

bool Scope::contains(const QString &bssid) const
{
    const QString b = normaliseBssid(bssid);
    for (const ScopeEntry &e : entries) {
        if (normaliseBssid(e.bssid) == b)
            return true;
    }
    return false;
}

void Scope::add(const ScopeEntry &e)
{
    ScopeEntry copy = e;
    copy.bssid = normaliseBssid(copy.bssid);
    for (ScopeEntry &existing : entries) {
        if (normaliseBssid(existing.bssid) == copy.bssid) {
            existing = copy;
            return;
        }
    }
    entries.push_back(copy);
}

bool Scope::removeBssid(const QString &bssid)
{
    const QString b = normaliseBssid(bssid);
    for (int i = 0; i < entries.size(); ++i) {
        if (normaliseBssid(entries[i].bssid) == b) {
            entries.remove(i);
            return true;
        }
    }
    return false;
}

}
