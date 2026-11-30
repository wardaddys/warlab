#pragma once

#include <QColor>
#include <QPropertyAnimation>
#include <QVector>
#include <QWidget>

namespace wl {

class ArcGauge : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal displayValue READ displayValue WRITE setDisplayValue)

public:
    explicit ArcGauge(QWidget *parent = nullptr);

    void setRange(double lo, double hi);
    void setValue(double v, bool animate = true);
    void setUnit(const QString &unit);
    void setCaption(const QString &caption);
    void setDiameter(int px);
    void setColors(const QColor &a, const QColor &b);
    void setDecimals(int decimals);

    qreal displayValue() const { return m_display; }
    void setDisplayValue(qreal v);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    double m_lo = 0.0;
    double m_hi = 100.0;
    double m_value = 0.0;
    double m_display = 0.0;
    QString m_unit;
    QString m_caption;
    QColor m_c1;
    QColor m_c2;
    int m_diameter = 120;
    int m_decimals = 1;
    QPropertyAnimation *m_anim = nullptr;
};

class RingGauge : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal displayValue READ displayValue WRITE setDisplayValue)

public:
    explicit RingGauge(QWidget *parent = nullptr);

    void setFraction(qreal f, bool animate = true);
    void setColour(const QColor &c);
    void setCentreText(const QString &big, const QString &small = QString());
    void setDiameter(int px);

    qreal displayValue() const { return m_display; }
    void setDisplayValue(qreal v);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    qreal m_fraction = 0.0;
    qreal m_display = 0.0;
    QColor m_colour;
    QString m_big;
    QString m_small;
    int m_diameter = 120;
    QPropertyAnimation *m_anim = nullptr;
};

class Sparkline : public QWidget
{
    Q_OBJECT

public:
    explicit Sparkline(QWidget *parent = nullptr);

    void push(double v);
    void setData(const QVector<double> &data);
    void clear();
    void setColour(const QColor &c);
    void setMaxSamples(int n);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<double> m_data;
    int m_max = 64;
    QColor m_colour;
};

class LiveChart : public QWidget
{
    Q_OBJECT

public:
    explicit LiveChart(QWidget *parent = nullptr);

    void push(double v);
    void setData(const QVector<double> &data);
    void clear();
    void setUnit(const QString &unit);
    void setColour(const QColor &c);
    void setMaxSamples(int n);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QVector<double> m_data;
    int m_max = 240;
    int m_hover = -1;
    QString m_unit;
    QColor m_colour;
};

class BarSeries : public QWidget
{
    Q_OBJECT

public:
    explicit BarSeries(QWidget *parent = nullptr);

    void setBars(const QVector<int> &values, const QStringList &labels);
    void setHighlight(int index);
    void setUnit(const QString &unit);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<int> m_values;
    QStringList m_labels;
    int m_highlight = -1;
    QString m_unit;
};

class SignalBars : public QWidget
{
    Q_OBJECT

public:
    explicit SignalBars(QWidget *parent = nullptr);

    void setDbm(int dbm);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_dbm = -100;
};

class ChannelDial : public QWidget
{
    Q_OBJECT

public:
    explicit ChannelDial(QWidget *parent = nullptr);

    void setChannel(int channel);
    int channel() const { return m_channel; }
    void setLegalChannels(const QStringList &channels);
    void setDiameter(int px);

    QSize sizeHint() const override;

signals:
    void channelChanged(int channel);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void pickFrom(const QPointF &pos);
    int m_channel = 6;
    QStringList m_legal;
    int m_diameter = 200;
};

}
