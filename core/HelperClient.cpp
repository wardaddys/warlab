#include "core/HelperClient.h"
#include "core/Proc.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QProcess>

namespace wl {

namespace {

QString installedHelper()
{
    return QStringLiteral("/usr/libexec/warlab-helper");
}

}

HelperClient::HelperClient(QObject *parent)
    : QObject(parent)
{
    const QByteArray env = qgetenv("WARLAB_HELPER");
    if (!env.isEmpty() && QFileInfo::exists(QString::fromLocal8Bit(env)))
        m_helper = QString::fromLocal8Bit(env);
    else if (QFileInfo::exists(installedHelper()))
        m_helper = installedHelper();
    else {
        const QString sibling =
            QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("warlab-helper"));
        if (QFileInfo::exists(sibling))
            m_helper = sibling;
    }
}

HelperClient::~HelperClient()
{
    cancel();
}

QString HelperClient::helperPath() const
{
    return m_helper;
}

bool HelperClient::available() const
{
    return !m_helper.isEmpty();
}

QStringList HelperClient::argvFor(const QString &helperPath, const QString &action,
                                  const QJsonObject &params)
{
    QStringList argv;
    argv << QStringLiteral("pkexec") << helperPath << action;
    if (!params.isEmpty())
        argv << QString::fromUtf8(QJsonDocument(params).toJson(QJsonDocument::Compact));
    return argv;
}

void HelperClient::call(const QString &action, const QJsonObject &params)
{
    m_queue.enqueue({action, params});
    emit queueChanged(m_queue.size());
    pump();
}

void HelperClient::unlock()
{
    if (!available()) {
        setUnlocked(false);
        return;
    }
    m_queue.enqueue({QStringLiteral("ping"), {}});
    emit queueChanged(m_queue.size());
    pump();
}

void HelperClient::stop()
{
    m_queue.clear();
    emit queueChanged(0);
    if (m_broker && m_broker->state() != QProcess::NotRunning)
        m_broker->write(QByteArrayLiteral("{\"action\":\"stop\"}\n"));
}

void HelperClient::setUnlocked(bool on)
{
    if (m_unlocked == on)
        return;
    m_unlocked = on;
    emit lockStateChanged(on);
}

bool HelperClient::ensureBroker()
{
    if (m_broker && m_broker->state() != QProcess::NotRunning)
        return true;
    if (m_helper.isEmpty())
        return false;

    m_buf.clear();
    m_broker = new QProcess(this);
    m_broker->setProgram(QStringLiteral("pkexec"));
    m_broker->setArguments({m_helper, QStringLiteral("--serve")});
    m_broker->setProcessChannelMode(QProcess::SeparateChannels);

    connect(m_broker, &QProcess::readyReadStandardOutput, this, &HelperClient::handleStdout);
    connect(m_broker, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            brokerDied(QStringLiteral("pkexec failed to start"));
    });
    connect(m_broker, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus) {

                brokerDied(code == 126 ? QStringLiteral("authentication dismissed or not authorised")
                           : code == 127 ? QStringLiteral("helper not installed")
                                         : QStringLiteral("privileged helper exited (code %1)").arg(code));
            });

    m_broker->start();

    if (!m_broker->waitForStarted(5000)) {
        m_broker->deleteLater();
        m_broker = nullptr;
        return false;
    }
    return true;
}

void HelperClient::pump()
{
    if (m_awaiting || m_queue.isEmpty())
        return;

    if (!ensureBroker()) {
        failHead(QStringLiteral("helper not available — build warlab-helper or install it"));
        return;
    }

    const Request req = m_queue.dequeue();
    m_currentAction = req.action;
    m_awaiting = true;

    QJsonObject msg;
    msg[QStringLiteral("action")] = req.action;
    if (!req.params.isEmpty())
        msg[QStringLiteral("params")] = req.params;
    QByteArray line = QJsonDocument(msg).toJson(QJsonDocument::Compact);
    line.append('\n');
    m_broker->write(line);
}

void HelperClient::handleStdout()
{
    if (!m_broker)
        return;
    m_buf += m_broker->readAllStandardOutput();

    int nl = -1;
    while ((nl = m_buf.indexOf('\n')) >= 0) {
        const QByteArray lineBytes = m_buf.left(nl);
        m_buf.remove(0, nl + 1);
        if (lineBytes.trimmed().isEmpty() || !m_awaiting)
            continue;

        const QString action = m_currentAction;
        m_currentAction.clear();
        m_awaiting = false;

        QJsonParseError pe{};
        const QJsonDocument doc = QJsonDocument::fromJson(lineBytes, &pe);
        QJsonObject reply;
        if (pe.error == QJsonParseError::NoError && doc.isObject()) {
            reply = doc.object();
        } else {
            reply[QStringLiteral("ok")] = false;
            reply[QStringLiteral("error")] = QStringLiteral("could not parse helper reply");
        }

        if (action == QLatin1String("ping")) {
            setUnlocked(reply.value(QStringLiteral("ok")).toBool());
        } else {
            setUnlocked(true);
            emit finished(action, reply);
        }
        emit queueChanged(m_queue.size());
        pump();
    }
}

void HelperClient::failHead(const QString &error)
{
    if (m_queue.isEmpty())
        return;
    const Request req = m_queue.dequeue();
    QJsonObject reply;
    reply[QStringLiteral("ok")] = false;
    reply[QStringLiteral("exit")] = -1;
    reply[QStringLiteral("error")] = error;
    emit finished(req.action, reply);
    emit queueChanged(m_queue.size());
    QMetaObject::invokeMethod(this, [this] { pump(); }, Qt::QueuedConnection);
}

void HelperClient::brokerDied(const QString &why)
{
    if (m_broker) {
        m_broker->disconnect(this);
        m_broker->deleteLater();
        m_broker = nullptr;
    }
    m_buf.clear();
    if (m_awaiting) {
        const QString action = m_currentAction;
        m_currentAction.clear();
        m_awaiting = false;
        if (action != QLatin1String("ping")) {
            QJsonObject reply;
            reply[QStringLiteral("ok")] = false;
            reply[QStringLiteral("error")] = why;
            emit finished(action, reply);
        }
    }
    setUnlocked(false);
    emit queueChanged(m_queue.size());
}

void HelperClient::cancel()
{
    m_queue.clear();
    if (m_broker) {
        m_broker->disconnect(this);
        m_broker->kill();
        m_broker->waitForFinished(1000);
        m_broker->deleteLater();
        m_broker = nullptr;
    }
    m_buf.clear();
    m_currentAction.clear();
    m_awaiting = false;
    setUnlocked(false);
    emit queueChanged(0);
}

}
