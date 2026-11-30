#pragma once

#include "core/Adapter.h"

#include <QString>
#include <QWidget>

class QLabel;
class QPushButton;

namespace wl {

class ArcGauge;
class Sparkline;

class Card : public QWidget
{
    Q_OBJECT

public:
    explicit Card(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
};

class StatCard : public Card
{
    Q_OBJECT

public:
    explicit StatCard(QWidget *parent = nullptr);

    void setCaption(const QString &caption);
    void setValue(const QString &value);
    void setUnit(const QString &unit);

private:
    QLabel *m_caption = nullptr;
    QLabel *m_value = nullptr;
    QLabel *m_unit = nullptr;
};

class AdapterCard : public Card
{
    Q_OBJECT

public:
    explicit AdapterCard(const QString &id, QWidget *parent = nullptr);

    QString adapterId() const { return m_id; }

    void setAdapter(const Adapter &adapter);

    void setAbsent(const QString &lastUsbPath = QString(), const QString &lastPermMac = QString());

    QString specText() const { return m_spec; }

signals:
    void detailsRequested(const QString &id);

private:
    void setPresentLook(bool present);

    QString m_id;
    QString m_spec;
    bool m_present = false;
    QString m_lastIface;

    QLabel *m_title = nullptr;
    QLabel *m_state = nullptr;
    ArcGauge *m_gauge = nullptr;
    QLabel *m_chip = nullptr;
    QLabel *m_driver = nullptr;
    QLabel *m_where = nullptr;
    QLabel *m_perm = nullptr;
    QLabel *m_current = nullptr;
    Sparkline *m_spark = nullptr;
    QLabel *m_sparkCaption = nullptr;
    QPushButton *m_usb = nullptr;
    QPushButton *m_copy = nullptr;
    QPushButton *m_details = nullptr;
};

}
