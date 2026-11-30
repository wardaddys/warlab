#include "gui/widgets/Cards.h"
#include "gui/Theme.h"
#include "gui/widgets/Charts.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QPushButton>

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>

namespace wl {

Card::Card(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, false);
}

void Card::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.addRoundedRect(r, theme::radiusCard(), theme::radiusCard());
    p.fillPath(path, theme::bgCard());

    QLinearGradient hi(r.topLeft(), QPointF(r.left(), r.top() + 2));
    hi.setColorAt(0, theme::highlightTop());
    hi.setColorAt(1, Qt::transparent);
    p.fillPath(path, hi);

    p.setPen(QPen(theme::hairline(), 1));
    p.drawPath(path);
}

StatCard::StatCard(QWidget *parent)
    : Card(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(16, 14, 16, 14);
    v->setSpacing(2);

    m_caption = new QLabel(this);
    m_caption->setFont(theme::uiFont(12, QFont::DemiBold));
    m_caption->setStyleSheet(QStringLiteral("color: #6E7681;"));

    auto *row = new QHBoxLayout();
    row->setSpacing(6);
    m_value = new QLabel(QStringLiteral("—"), this);
    m_value->setFont(theme::uiFont(28, QFont::DemiBold, true));
    m_value->setStyleSheet(QStringLiteral("color: #F5F6F8;"));
    m_unit = new QLabel(this);
    m_unit->setFont(theme::uiFont(13));
    m_unit->setStyleSheet(QStringLiteral("color: #A3AAB5;"));
    row->addWidget(m_value, 0, Qt::AlignBottom);
    row->addWidget(m_unit, 0, Qt::AlignBottom);
    row->addStretch(1);

    v->addWidget(m_caption);
    v->addLayout(row);
}

void StatCard::setCaption(const QString &caption) { m_caption->setText(caption.toUpper()); }
void StatCard::setValue(const QString &value)     { m_value->setText(value); }
void StatCard::setUnit(const QString &unit)       { m_unit->setText(unit); }

namespace {

QColor stateColour(const QString &state)
{
    if (state == QLatin1String("monitor")) return theme::info();
    if (state == QLatin1String("managed")) return theme::success();
    if (state == QLatin1String("AP"))      return theme::accent();
    if (state == QLatin1String("down"))    return theme::warning();
    return theme::idle();
}

QLabel *specLabel(QWidget *parent, bool mono, const QColor &c)
{
    auto *l = new QLabel(parent);
    l->setFont(mono ? theme::monoFont(12) : theme::uiFont(13, QFont::DemiBold));
    l->setStyleSheet(QStringLiteral("color: %1;").arg(c.name()));
    l->setTextInteractionFlags(Qt::TextSelectableByMouse);
    return l;
}

QPushButton *ghostButton(const QString &text, QWidget *parent)
{
    auto *b = new QPushButton(text, parent);
    b->setProperty("ghost", true);
    b->setFixedHeight(28);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

}

AdapterCard::AdapterCard(const QString &id, QWidget *parent)
    : Card(parent)
    , m_id(id)
{
    setMinimumWidth(340);
    setAccessibleName(QStringLiteral("Adapter %1").arg(id));

    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(18, 16, 18, 16);
    v->setSpacing(10);

    auto *top = new QHBoxLayout();
    m_title = new QLabel(QStringLiteral("Adapter %1").arg(id), this);
    m_title->setFont(theme::uiFont(16, QFont::DemiBold, true));
    m_title->setStyleSheet(QStringLiteral("color: #F5F6F8;"));
    m_state = new QLabel(this);
    m_state->setFont(theme::uiFont(12, QFont::DemiBold));
    m_state->setTextFormat(Qt::RichText);
    top->addWidget(m_title);
    top->addStretch(1);
    top->addWidget(m_state);
    v->addLayout(top);

    auto *mid = new QHBoxLayout();
    mid->setSpacing(16);
    m_gauge = new ArcGauge(this);
    m_gauge->setDiameter(120);
    m_gauge->setRange(0.0, 20.0);
    m_gauge->setUnit(QStringLiteral("dBm"));
    m_gauge->setCaption(QStringLiteral("TX power"));
    m_gauge->setDecimals(1);
    m_gauge->setValue(0.0, false);
    m_gauge->setAccessibleName(QStringLiteral("Adapter %1 TX power").arg(id));
    mid->addWidget(m_gauge, 0, Qt::AlignTop);

    auto *spec = new QVBoxLayout();
    spec->setSpacing(3);
    m_chip = specLabel(this, false, theme::textPrimary());
    m_driver = specLabel(this, true, theme::textSecondary());
    m_where = specLabel(this, true, theme::textSecondary());
    m_perm = specLabel(this, true, theme::textPrimary());
    m_perm->setToolTip(QStringLiteral("Permanent (efuse) MAC — the adapter's identity"));
    m_current = specLabel(this, true, theme::textTertiary());
    m_current->setToolTip(QStringLiteral("Current interface MAC — NetworkManager may randomise it"));
    spec->addWidget(m_chip);
    spec->addWidget(m_driver);
    spec->addWidget(m_where);
    spec->addWidget(m_perm);
    spec->addWidget(m_current);
    spec->addStretch(1);
    mid->addLayout(spec, 1);
    v->addLayout(mid);

    auto *sparkRow = new QHBoxLayout();
    m_spark = new Sparkline(this);
    m_spark->setColour(theme::accent());
    m_spark->setMinimumHeight(24);
    m_sparkCaption = new QLabel(this);
    m_sparkCaption->setFont(theme::uiFont(12));
    m_sparkCaption->setStyleSheet(QStringLiteral("color: #6E7681;"));
    sparkRow->addWidget(m_spark, 1);
    sparkRow->addWidget(m_sparkCaption);
    v->addLayout(sparkRow);

    auto *btns = new QHBoxLayout();
    btns->setSpacing(8);
    m_usb = ghostButton(QStringLiteral("USB off"), this);
    m_usb->setEnabled(false);
    m_usb->setToolTip(QStringLiteral("Disabled: Phase 1 is read-only. USB authorize toggling "
                                     "is a config action (class C) and needs the helper."));
    m_copy = ghostButton(QStringLiteral("Copy"), this);
    m_copy->setToolTip(QStringLiteral("Copy this adapter's spec to the clipboard"));
    m_details = ghostButton(QStringLiteral("Details"), this);
    m_details->setToolTip(QStringLiteral("Show the full `iw phy` capability dump below"));
    btns->addWidget(m_usb);
    btns->addWidget(m_copy);
    btns->addWidget(m_details);
    btns->addStretch(1);
    v->addLayout(btns);

    connect(m_copy, &QPushButton::clicked, this, [this] {
        if (!m_spec.isEmpty())
            QGuiApplication::clipboard()->setText(m_spec);
    });
    connect(m_details, &QPushButton::clicked, this, [this] { emit detailsRequested(m_id); });

    setAbsent();
}

void AdapterCard::setPresentLook(bool present)
{
    m_present = present;
    m_copy->setEnabled(present);
    m_details->setEnabled(present);
    m_gauge->setEnabled(present);
    m_title->setStyleSheet(present ? QStringLiteral("color: #F5F6F8;")
                                   : QStringLiteral("color: #6E7681;"));
}

void AdapterCard::setAdapter(const Adapter &a)
{
    const QString state = a.stateLabel();
    QString detail;
    if (a.channel > 0)
        detail = QStringLiteral("ch %1").arg(a.channel);
    else if (a.linked)
        detail = a.linkSsid;
    else
        detail = QStringLiteral("idle");
    if (a.rfkillBlocked)
        detail = QStringLiteral("rfkill blocked");
    m_state->setText(QStringLiteral("<span style='color:%1'>●</span> "
                                    "<span style='color:#A3AAB5'>%2 · %3</span>")
                         .arg(stateColour(state).name(), state.toUpper().toHtmlEscaped(),
                              detail.toHtmlEscaped()));
    m_state->setAccessibleName(QStringLiteral("%1, %2").arg(state, detail));

    const double maxTx = a.maxTxPowerDbm > 0 ? a.maxTxPowerDbm : 20.0;
    m_gauge->setRange(0.0, maxTx);
    if (!m_present || qAbs(m_gauge->displayValue() - a.txPowerDbm) > 0.05)
        m_gauge->setValue(a.txPowerDbm, m_present);

    m_chip->setText(a.chip);
    m_driver->setText(a.driver.isEmpty() ? QStringLiteral("driver: —") : a.driver);
    m_where->setText(QStringLiteral("USB %1 · %2 · %3").arg(a.usbPath, a.iface, a.phy));
    m_perm->setText(a.permMac.isEmpty() ? QStringLiteral("perm MAC unknown") : a.permMac);
    m_current->setText(QStringLiteral("now %1").arg(a.currentMac));

    if (a.iface != m_lastIface)
        m_spark->clear();
    m_lastIface = a.iface;
    if (a.linked) {
        m_spark->push(a.signalDbm);
        m_sparkCaption->setText(QStringLiteral("%1 dBm").arg(a.signalDbm));
    } else {
        m_spark->clear();
        m_sparkCaption->setText(QStringLiteral("idle · not associated"));
    }

    m_spec = QStringLiteral(
                 "%1\n"
                 "chip        %2 (%3:%4)\n"
                 "driver      %5\n"
                 "usb path    %6\n"
                 "usb serial  %7\n"
                 "perm mac    %8\n"
                 "current mac %9\n")
                 .arg(a.displayName(), a.chip, a.vendorId, a.productId, a.driver,
                      a.usbPath, a.serial, a.permMac, a.currentMac)
             + QStringLiteral(
                 "iface/phy   %1 / %2\n"
                 "state       %3\n"
                 "tx power    %4 dBm (max %5)\n"
                 "reg domain  %6\n"
                 "modes       %7\n"
                 "bands       %8\n"
                 "channels    %9\n")
                 .arg(a.iface, a.phy, state, QString::number(a.txPowerDbm, 'f', 1),
                      QString::number(a.maxTxPowerDbm), a.regDomain,
                      a.modes.join(QStringLiteral(", ")), a.bands.join(QStringLiteral(", ")),
                      a.channels.join(QLatin1Char(',')))
             + QStringLiteral("no-IR       %1\n").arg(a.noIrChannels.join(QLatin1Char(',')));

    setPresentLook(true);
}

void AdapterCard::setAbsent(const QString &lastUsbPath, const QString &lastPermMac)
{
    m_state->setText(QStringLiteral("<span style='color:%1'>●</span> "
                                    "<span style='color:#6E7681'>ABSENT</span>")
                         .arg(theme::idle().name()));
    m_state->setAccessibleName(QStringLiteral("absent"));
    m_gauge->setValue(0.0, false);
    m_chip->setText(QStringLiteral("not connected"));
    m_driver->setText(QString());
    m_where->setText(lastUsbPath.isEmpty() ? QStringLiteral("not seen yet")
                                           : QStringLiteral("last seen on USB %1").arg(lastUsbPath));
    m_perm->setText(lastPermMac);
    m_current->setText(QString());
    m_spark->clear();
    m_sparkCaption->setText(QStringLiteral("plug it in — the letter is kept"));
    m_spec.clear();
    m_lastIface.clear();
    setPresentLook(false);
}

}
