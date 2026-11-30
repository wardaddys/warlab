#include "gui/widgets/Charts.h"
#include "gui/Theme.h"

#include <QConicalGradient>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>

namespace wl {

namespace {

constexpr qreal kSweep = 270.0;

QString formatValue(double v, int decimals)
{
    return QString::number(v, 'f', decimals);
}

}

ArcGauge::ArcGauge(QWidget *parent)
    : QWidget(parent)
    , m_c1(theme::accent())
    , m_c2(theme::info())
{
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setDiameter(m_diameter);
}

void ArcGauge::setRange(double lo, double hi)
{
    m_lo = lo;
    m_hi = hi;
    update();
}

void ArcGauge::setValue(double v, bool animate)
{
    m_value = v;
    if (!animate) {
        m_display = v;
        update();
        return;
    }
    if (!m_anim) {
        m_anim = new QPropertyAnimation(this, "displayValue", this);
        m_anim->setDuration(320);
        m_anim->setEasingCurve(QEasingCurve(QEasingCurve::OutCubic));
    }
    m_anim->stop();
    m_anim->setStartValue(m_display);
    m_anim->setEndValue(v);
    m_anim->start();
}

void ArcGauge::setUnit(const QString &unit) { m_unit = unit; update(); }
void ArcGauge::setCaption(const QString &caption) { m_caption = caption; update(); }
void ArcGauge::setColors(const QColor &a, const QColor &b) { m_c1 = a; m_c2 = b; update(); }
void ArcGauge::setDecimals(int decimals) { m_decimals = decimals; update(); }

void ArcGauge::setDiameter(int px)
{
    m_diameter = px;
    setFixedSize(px, px);
    setMinimumSize(px, px);
    update();
}

void ArcGauge::setDisplayValue(qreal v)
{
    m_display = v;
    update();
}

QSize ArcGauge::sizeHint() const
{
    return QSize(m_diameter, m_diameter);
}

void ArcGauge::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const qreal side = qMin(width(), height());
    const qreal stroke = qMax(5.0, side * 0.072);
    const QRectF full(0, 0, side, side);
    const QRectF arcRect = full.adjusted(stroke / 2 + 1, stroke / 2 + 1,
                                         -stroke / 2 - 1, -stroke / 2 - 1);

    QPen track(QColor(255, 255, 255, 18), stroke, Qt::SolidLine, Qt::RoundCap);
    p.setPen(track);
    p.drawArc(arcRect, static_cast<int>(225 * 16), static_cast<int>(-kSweep * 16));

    const double span = (m_hi > m_lo) ? (m_display - m_lo) / (m_hi - m_lo) : 0.0;
    const double frac = qBound(0.0, span, 1.0);

    if (frac > 0.001) {
        QConicalGradient grad(full.center(), 90.0);
        grad.setColorAt(0.00, m_c1);
        grad.setColorAt(0.45, m_c2);
        grad.setColorAt(0.85, m_c1);
        grad.setColorAt(1.00, m_c1);
        QPen valuePen(QBrush(grad), stroke, Qt::SolidLine, Qt::RoundCap);
        p.setPen(valuePen);
        p.drawArc(arcRect, static_cast<int>(225 * 16),
                  static_cast<int>(-kSweep * 16 * frac));
    }

    const qreal valueSize = qMax(12.0, side * 0.235);
    p.setFont(theme::uiFont(static_cast<int>(valueSize), QFont::DemiBold, true));
    p.setPen(theme::textPrimary());
    QRectF valueRect(0, side * 0.28, side, side * 0.30);
    p.drawText(valueRect, Qt::AlignCenter, formatValue(m_display, m_decimals));

    if (!m_unit.isEmpty()) {
        p.setFont(theme::uiFont(qMax(8, static_cast<int>(side * 0.082))));
        p.setPen(theme::textTertiary());
        QRectF unitRect(0, side * 0.55, side, side * 0.14);
        p.drawText(unitRect, Qt::AlignCenter, m_unit);
    }

    if (!m_caption.isEmpty()) {
        p.setFont(theme::uiFont(qMax(8, static_cast<int>(side * 0.070))));
        p.setPen(theme::textTertiary());
        QRectF capRect(0, side * 0.72, side, side * 0.14);
        p.drawText(capRect, Qt::AlignCenter, m_caption);
    }
}

RingGauge::RingGauge(QWidget *parent)
    : QWidget(parent)
    , m_colour(theme::accent())
{
    setDiameter(m_diameter);
}

void RingGauge::setFraction(qreal f, bool animate)
{
    m_fraction = qBound<qreal>(0.0, f, 1.0);
    if (!animate) {
        m_display = m_fraction;
        update();
        return;
    }
    if (!m_anim) {
        m_anim = new QPropertyAnimation(this, "displayValue", this);
        m_anim->setDuration(180);
        m_anim->setEasingCurve(QEasingCurve::OutCubic);
    }
    m_anim->stop();
    m_anim->setStartValue(m_display);
    m_anim->setEndValue(m_fraction);
    m_anim->start();
}

void RingGauge::setColour(const QColor &c) { m_colour = c; update(); }

void RingGauge::setCentreText(const QString &big, const QString &small)
{
    m_big = big;
    m_small = small;
    update();
}

void RingGauge::setDiameter(int px)
{
    m_diameter = px;
    setFixedSize(px, px);
    setMinimumSize(px, px);
    update();
}

void RingGauge::setDisplayValue(qreal v) { m_display = v; update(); }

QSize RingGauge::sizeHint() const { return QSize(m_diameter, m_diameter); }

void RingGauge::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const qreal side = qMin(width(), height());
    const qreal stroke = qMax(5.0, side * 0.075);
    const QRectF full(0, 0, side, side);
    const QRectF arcRect = full.adjusted(stroke / 2 + 1, stroke / 2 + 1,
                                         -stroke / 2 - 1, -stroke / 2 - 1);

    p.setPen(QPen(QColor(255, 255, 255, 18), stroke, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(arcRect, 90 * 16, -360 * 16);

    if (m_display > 0.001) {
        p.setPen(QPen(m_colour, stroke, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(arcRect, 90 * 16, static_cast<int>(-360 * 16 * m_display));
    }

    if (!m_big.isEmpty()) {
        p.setFont(theme::uiFont(static_cast<int>(qMax(11.0, side * 0.22)), QFont::DemiBold, true));
        p.setPen(theme::textPrimary());
        QRectF r(0, side * 0.30, side, side * 0.26);
        p.drawText(r, Qt::AlignCenter, m_big);
    }
    if (!m_small.isEmpty()) {
        p.setFont(theme::uiFont(qMax(8, static_cast<int>(side * 0.085))));
        p.setPen(theme::textTertiary());
        QRectF r(0, side * 0.55, side, side * 0.16);
        p.drawText(r, Qt::AlignCenter, m_small);
    }
}

Sparkline::Sparkline(QWidget *parent)
    : QWidget(parent)
    , m_colour(theme::accent())
{
    setMinimumHeight(28);
}

void Sparkline::push(double v)
{
    m_data.push_back(v);
    while (m_data.size() > m_max)
        m_data.removeFirst();
    update();
}

void Sparkline::setData(const QVector<double> &data)
{
    m_data = data;
    while (m_data.size() > m_max)
        m_data.removeFirst();
    update();
}

void Sparkline::clear()
{
    m_data.clear();
    update();
}

void Sparkline::setColour(const QColor &c) { m_colour = c; update(); }
void Sparkline::setMaxSamples(int n) { m_max = qMax(2, n); }

QSize Sparkline::sizeHint() const { return QSize(180, 36); }

void Sparkline::paintEvent(QPaintEvent *)
{
    if (m_data.size() < 2)
        return;

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const qreal w = width();
    const qreal h = height();
    double lo = *std::min_element(m_data.begin(), m_data.end());
    double hi = *std::max_element(m_data.begin(), m_data.end());
    if (hi - lo < 1e-9) {
        hi = lo + 1.0;
        lo -= 1.0;
    }

    QPainterPath path;
    const int n = m_data.size();
    for (int i = 0; i < n; ++i) {
        const qreal x = n == 1 ? 0.0 : (w * i) / (n - 1);
        const qreal y = h - 2.0 - ((m_data[i] - lo) / (hi - lo)) * (h - 4.0);
        if (i == 0)
            path.moveTo(x, y);
        else
            path.lineTo(x, y);
    }

    QPainterPath fill = path;
    fill.lineTo(w, h);
    fill.lineTo(0, h);
    fill.closeSubpath();

    QLinearGradient g(0, 0, 0, h);
    QColor top = m_colour;
    top.setAlpha(58);
    QColor bottom = m_colour;
    bottom.setAlpha(0);
    g.setColorAt(0.0, top);
    g.setColorAt(1.0, bottom);
    p.fillPath(fill, g);

    p.setPen(QPen(m_colour, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(path);

    const QPointF last(w, h - 2.0 - ((m_data.last() - lo) / (hi - lo)) * (h - 4.0));
    p.setPen(Qt::NoPen);
    p.setBrush(m_colour);
    p.drawEllipse(last, 2.2, 2.2);
}

LiveChart::LiveChart(QWidget *parent)
    : QWidget(parent)
    , m_colour(theme::accent())
{
    setMinimumHeight(120);
    setMouseTracking(true);
}

void LiveChart::push(double v)
{
    m_data.push_back(v);
    while (m_data.size() > m_max)
        m_data.removeFirst();
    update();
}

void LiveChart::setData(const QVector<double> &data)
{
    m_data = data;
    while (m_data.size() > m_max)
        m_data.removeFirst();
    update();
}

void LiveChart::clear()
{
    m_data.clear();
    m_hover = -1;
    update();
}

void LiveChart::setUnit(const QString &unit) { m_unit = unit; update(); }
void LiveChart::setColour(const QColor &c) { m_colour = c; update(); }
void LiveChart::setMaxSamples(int n) { m_max = qMax(2, n); }

QSize LiveChart::sizeHint() const { return QSize(640, 160); }

void LiveChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF area(8, 10, width() - 16, height() - 30);

    p.setPen(QPen(QColor(255, 255, 255, 14), 1));
    for (int i = 1; i <= 3; ++i) {
        const qreal y = area.top() + area.height() * i / 4.0;
        p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
    }

    if (m_data.size() < 2) {
        p.setFont(theme::uiFont(11));
        p.setPen(theme::textTertiary());
        p.drawText(area, Qt::AlignCenter, QStringLiteral("no data yet"));
        return;
    }

    double lo = *std::min_element(m_data.begin(), m_data.end());
    double hi = *std::max_element(m_data.begin(), m_data.end());
    lo = qMin(lo, 0.0);
    if (hi - lo < 1e-9)
        hi = lo + 1.0;

    const int n = m_data.size();
    auto pointAt = [&](int i) {
        const qreal x = area.left() + (area.width() * i) / qMax(1, m_max - 1);
        const qreal y = area.bottom() - ((m_data[i] - lo) / (hi - lo)) * area.height();
        return QPointF(x, y);
    };

    QPainterPath path;
    for (int i = 0; i < n; ++i) {
        const QPointF pt = pointAt(i);
        if (i == 0)
            path.moveTo(pt);
        else
            path.lineTo(pt);
    }

    QPainterPath fill = path;
    fill.lineTo(pointAt(n - 1).x(), area.bottom());
    fill.lineTo(pointAt(0).x(), area.bottom());
    fill.closeSubpath();

    QLinearGradient g(0, area.top(), 0, area.bottom());
    QColor top = m_colour;
    top.setAlpha(52);
    QColor bottom = m_colour;
    bottom.setAlpha(0);
    g.setColorAt(0.0, top);
    g.setColorAt(1.0, bottom);
    p.fillPath(fill, g);

    p.setPen(QPen(m_colour, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(path);

    p.setFont(theme::uiFont(10));
    p.setPen(theme::textTertiary());
    p.drawText(QRectF(area.left(), area.bottom() + 4, 90, 16), Qt::AlignLeft,
               formatValue(lo, 0) + QLatin1Char(' ') + m_unit);
    p.drawText(QRectF(area.right() - 90, area.bottom() + 4, 90, 16), Qt::AlignRight,
               formatValue(hi, 0) + QLatin1Char(' ') + m_unit);

    if (m_hover >= 0 && m_hover < n) {
        const QPointF pt = pointAt(m_hover);
        p.setPen(QPen(QColor(255, 255, 255, 40), 1, Qt::DashLine));
        p.drawLine(QPointF(pt.x(), area.top()), QPointF(pt.x(), area.bottom()));
        p.setPen(Qt::NoPen);
        p.setBrush(m_colour);
        p.drawEllipse(pt, 3.2, 3.2);

        const QString label = formatValue(m_data[m_hover], 1) + QLatin1Char(' ') + m_unit;
        QFontMetrics fm(theme::uiFont(10));
        const qreal tw = fm.horizontalAdvance(label) + 14;
        QRectF box(pt.x() - tw / 2, qMax(area.top(), pt.y() - 26), tw, 20);
        p.setBrush(theme::bgElevated());
        p.setPen(QPen(QColor(255, 255, 255, 26), 1));
        p.drawRoundedRect(box, 6, 6);
        p.setPen(theme::textPrimary());
        p.drawText(box, Qt::AlignCenter, label);
    }
}

void LiveChart::mouseMoveEvent(QMouseEvent *event)
{
    if (m_data.size() < 2) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    const QRectF area(8, 10, width() - 16, height() - 30);
    const qreal rel = (event->position().x() - area.left()) / qMax(1.0, area.width());
    const int idx = qRound(rel * (m_max - 1));
    m_hover = qBound(0, idx, m_data.size() - 1);
    update();
}

void LiveChart::leaveEvent(QEvent *event)
{
    m_hover = -1;
    update();
    QWidget::leaveEvent(event);
}

BarSeries::BarSeries(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(90);
}

void BarSeries::setBars(const QVector<int> &values, const QStringList &labels)
{
    m_values = values;
    m_labels = labels;
    update();
}

void BarSeries::setHighlight(int index) { m_highlight = index; update(); }
void BarSeries::setUnit(const QString &unit) { m_unit = unit; update(); }

QSize BarSeries::sizeHint() const { return QSize(640, 110); }

void BarSeries::paintEvent(QPaintEvent *)
{
    if (m_values.isEmpty())
        return;

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF area(8, 8, width() - 16, height() - 28);
    int hi = *std::max_element(m_values.begin(), m_values.end());
    if (hi <= 0)
        hi = 1;

    const int n = m_values.size();
    const qreal slot = area.width() / qMax(1, n);
    const qreal barW = qMax(4.0, slot * 0.55);

    for (int i = 0; i < n; ++i) {
        const qreal h = (m_values[i] / static_cast<qreal>(hi)) * area.height();
        const qreal x = area.left() + slot * i + (slot - barW) / 2;
        const QRectF bar(x, area.bottom() - h, barW, h);
        QColor c = (i == m_highlight) ? theme::accent() : QColor(255, 255, 255, 46);
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawRoundedRect(bar, 4, 4);
    }

    p.setFont(theme::uiFont(10));
    p.setPen(theme::textTertiary());
    for (int i = 0; i < n && i < m_labels.size(); ++i) {
        const QRectF r(area.left() + slot * i, area.bottom() + 6, slot, 16);
        p.drawText(r, Qt::AlignCenter, m_labels[i]);
    }
}

SignalBars::SignalBars(QWidget *parent)
    : QWidget(parent)
{
    setFixedSize(30, 18);
}

void SignalBars::setDbm(int dbm)
{
    m_dbm = dbm;
    update();
}

QSize SignalBars::sizeHint() const { return QSize(30, 18); }

void SignalBars::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    int filled = 0;
    if (m_dbm >= -50)      filled = 4;
    else if (m_dbm >= -60) filled = 3;
    else if (m_dbm >= -70) filled = 2;
    else if (m_dbm >= -80) filled = 1;

    QColor on = filled >= 3 ? theme::success()
               : filled == 2 ? theme::warning()
                             : theme::danger();
    QColor off(255, 255, 255, 34);

    const qreal w = width() / 4.0;
    for (int i = 0; i < 4; ++i) {
        const qreal h = height() * (0.30 + 0.23 * i);
        const QRectF r(i * w + 1.5, height() - h, w - 3.5, h);
        p.setBrush(i < filled ? on : off);
        p.drawRoundedRect(r, 1.6, 1.6);
    }
}

ChannelDial::ChannelDial(QWidget *parent)
    : QWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
    setDiameter(m_diameter);
}

void ChannelDial::setChannel(int channel)
{
    const int c = qBound(1, channel, 14);
    if (c == m_channel)
        return;
    m_channel = c;
    update();
    emit channelChanged(m_channel);
}

void ChannelDial::setLegalChannels(const QStringList &channels)
{
    m_legal = channels;
    update();
}

void ChannelDial::setDiameter(int px)
{
    m_diameter = px;
    setFixedSize(px, px);
    setMinimumSize(px, px);
    update();
}

QSize ChannelDial::sizeHint() const { return QSize(m_diameter, m_diameter); }

void ChannelDial::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const qreal side = qMin(width(), height());
    const QPointF c(side / 2.0, side / 2.0);
    const qreal r = side * 0.44;

    p.setPen(QPen(QColor(255, 255, 255, 16), 1));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(c, r, r);

    for (int ch = 1; ch <= 14; ++ch) {
        const qreal t = (ch - 1) / 13.0;
        const qreal theta = qDegreesToRadians(225.0 - 270.0 * t);
        const qreal cosT = std::cos(theta);
        const qreal sinT = std::sin(theta);
        const bool legal = m_legal.isEmpty() || m_legal.contains(QString::number(ch));
        const bool selected = ch == m_channel;
        const qreal inner = r * (selected ? 0.74 : 0.82);
        const qreal outer = r * 0.96;
        QColor col = selected ? theme::accent()
                    : legal  ? QColor(255, 255, 255, 120)
                             : QColor(255, 255, 255, 34);
        p.setPen(QPen(col, selected ? 2.6 : 1.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(c.x() + cosT * inner, c.y() - sinT * inner),
                   QPointF(c.x() + cosT * outer, c.y() - sinT * outer));

        p.setFont(theme::uiFont(9));
        p.setPen(legal ? theme::textTertiary() : QColor(255, 255, 255, 26));
        const qreal lr = r * 1.10;
        QRectF labelRect(c.x() + cosT * lr - 9, c.y() - sinT * lr - 8, 18, 16);
        p.drawText(labelRect, Qt::AlignCenter, QString::number(ch));
    }

    const qreal t = (m_channel - 1) / 13.0;
    const qreal theta = qDegreesToRadians(225.0 - 270.0 * t);
    const QPointF tip(c.x() + std::cos(theta) * r * 0.70,
                      c.y() - std::sin(theta) * r * 0.70);

    QLinearGradient g(c, tip);
    g.setColorAt(0.0, theme::accent().lighter(130));
    g.setColorAt(1.0, theme::info());
    p.setPen(QPen(QBrush(g), 2.4, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(c, tip);
    p.setPen(Qt::NoPen);
    p.setBrush(theme::accent());
    p.drawEllipse(c, 4.0, 4.0);

    p.setFont(theme::uiFont(static_cast<int>(qMax(13.0, side * 0.13)), QFont::DemiBold, true));
    p.setPen(theme::textPrimary());
    p.drawText(QRectF(0, side * 0.30, side, side * 0.20), Qt::AlignCenter,
               QStringLiteral("ch %1").arg(m_channel));
    p.setFont(theme::uiFont(qMax(8, static_cast<int>(side * 0.062))));
    p.setPen(theme::textTertiary());
    const int freq = m_channel == 14 ? 2484 : 2412 + (m_channel - 1) * 5;
    p.drawText(QRectF(0, side * 0.48, side, side * 0.14), Qt::AlignCenter,
               QStringLiteral("%1 MHz").arg(freq));
}

void ChannelDial::pickFrom(const QPointF &pos)
{
    const qreal side = qMin(width(), height());
    const QPointF c(side / 2.0, side / 2.0);
    const qreal dx = pos.x() - c.x();
    const qreal dy = pos.y() - c.y();
    if (std::hypot(dx, dy) < side * 0.12)
        return;

    qreal angle = qRadiansToDegrees(std::atan2(-dy, dx));
    if (angle < 0)
        angle += 360.0;

    qreal rel = angle;
    if (rel > 225.0 && rel < 315.0) {

        rel = (rel - 225.0 < 315.0 - rel) ? 225.0 : 225.0 + 270.0;
    }
    if (rel > 225.0)
        rel -= 360.0;
    const qreal t = qBound(0.0, (225.0 - rel) / 270.0, 1.0);
    setChannel(qRound(1.0 + 13.0 * t));
}

void ChannelDial::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        pickFrom(event->position());
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void ChannelDial::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton) {
        pickFrom(event->position());
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void ChannelDial::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Left || event->key() == Qt::Key_Down) {
        setChannel(m_channel - 1);
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Right || event->key() == Qt::Key_Up) {
        setChannel(m_channel + 1);
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

}
