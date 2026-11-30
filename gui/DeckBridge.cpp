#include "gui/DeckBridge.h"

#include <QFileInfo>
#include <QSerialPort>
#include <QTimer>

namespace wl {

DeckBridge::DeckBridge(QObject *parent)
    : QObject(parent)
{
    m_reconnect = new QTimer(this);
    m_reconnect->setInterval(2000);
    connect(m_reconnect, &QTimer::timeout, this, &DeckBridge::tryOpen);
}

DeckBridge::~DeckBridge()
{
    stop();
}

void DeckBridge::setPortPath(const QString &path)
{
    if (path == m_portPath)
        return;
    m_portPath = path;
    handleClosed();
}

void DeckBridge::start()
{
    tryOpen();
    m_reconnect->start();
}

void DeckBridge::stop()
{
    m_reconnect->stop();
    handleClosed();
}

void DeckBridge::tryOpen()
{
    if (m_connected)
        return;
    if (!QFileInfo::exists(m_portPath))
        return;

    if (!m_port) {
        m_port = new QSerialPort(this);
        m_port->setBaudRate(QSerialPort::Baud115200);
        m_port->setDataBits(QSerialPort::Data8);
        m_port->setParity(QSerialPort::NoParity);
        m_port->setStopBits(QSerialPort::OneStop);
        m_port->setFlowControl(QSerialPort::NoFlowControl);
        connect(m_port, &QSerialPort::readyRead, this, &DeckBridge::onReadyRead);
        connect(m_port, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError e) {
            if (e != QSerialPort::NoError && e != QSerialPort::TimeoutError)
                handleClosed();
        });
    }

    m_port->setPortName(QFileInfo(m_portPath).fileName());
    if (!m_port->open(QIODevice::ReadOnly))
        return;

    m_buf.clear();
    m_connected = true;
    emit linkChanged(true);
}

void DeckBridge::onReadyRead()
{
    if (!m_port)
        return;
    m_buf += m_port->readAll();

    int nl = -1;
    while ((nl = m_buf.indexOf('\n')) >= 0) {
        const QByteArray lineBytes = m_buf.left(nl);
        m_buf.remove(0, nl + 1);
        const DeckFrame f = DeckTelemetry::parseLine(QString::fromUtf8(lineBytes));
        if (f.valid)
            emit frame(f);
    }
}

void DeckBridge::handleClosed()
{
    const bool was = m_connected;
    m_connected = false;
    m_buf.clear();
    if (m_port) {
        m_port->disconnect(this);
        if (m_port->isOpen())
            m_port->close();
        m_port->deleteLater();
        m_port = nullptr;
    }
    if (was)
        emit linkChanged(false);
}

}
