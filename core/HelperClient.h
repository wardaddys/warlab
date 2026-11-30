#pragma once

#include <QJsonObject>
#include <QObject>
#include <QQueue>
#include <QString>

class QProcess;

namespace wl {

class HelperClient : public QObject
{
    Q_OBJECT

public:
    explicit HelperClient(QObject *parent = nullptr);
    ~HelperClient() override;

    QString helperPath() const;
    bool available() const;

    bool busy() const { return m_awaiting; }
    bool unlocked() const { return m_unlocked; }

    void call(const QString &action, const QJsonObject &params = {});

    void unlock();

    void stop();

    void cancel();

    static QStringList argvFor(const QString &helperPath, const QString &action,
                               const QJsonObject &params);

signals:

    void finished(const QString &action, const QJsonObject &reply);
    void queueChanged(int pending);
    void lockStateChanged(bool unlocked);

private:
    struct Request
    {
        QString action;
        QJsonObject params;
    };

    bool ensureBroker();
    void pump();
    void handleStdout();
    void brokerDied(const QString &why);
    void failHead(const QString &error);
    void setUnlocked(bool on);

    QString m_helper;
    QProcess *m_broker = nullptr;
    QQueue<Request> m_queue;
    QString m_currentAction;
    QByteArray m_buf;
    bool m_awaiting = false;
    bool m_unlocked = false;
};

}
