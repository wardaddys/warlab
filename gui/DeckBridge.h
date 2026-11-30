#pragma once

#include "core/DeckTelemetry.h"

#include <QByteArray>
#include <QObject>
#include <QString>

class QSerialPort;
class QTimer;

namespace wl {

class DeckBridge : public QObject
{
    Q_OBJECT

public:
    explicit DeckBridge(QObject *parent = nullptr);
    ~DeckBridge() override;

    bool connected() const { return m_connected; }
    QString portPath() const { return m_portPath; }
    void setPortPath(const QString &path);

    void start();
    void stop();

signals:
    void linkChanged(bool connected);
    void frame(const wl::DeckFrame &frame);

private:
    void tryOpen();
    void onReadyRead();
    void handleClosed();

    QSerialPort *m_port = nullptr;
    QTimer *m_reconnect = nullptr;
    QByteArray m_buf;
    QString m_portPath = QStringLiteral("/dev/ttyACM0");
    bool m_connected = false;
};

}
