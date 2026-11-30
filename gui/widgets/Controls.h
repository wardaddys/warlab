#pragma once

#include <QColor>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QLabel;
class QVBoxLayout;
class QPlainTextEdit;

namespace wl {

class Pill : public QWidget
{
    Q_OBJECT

public:
    explicit Pill(QWidget *parent = nullptr);

    void setTitle(const QString &title);
    void setSubtitle(const QString &subtitle);
    void setDotColour(const QColor &c);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString m_title;
    QString m_subtitle;
    QColor m_dot;
};

class BannerBar : public QWidget
{
    Q_OBJECT

public:
    enum class Level { Info, Warning, Error, Success };

    explicit BannerBar(QWidget *parent = nullptr);

    void show(Level level, const QString &message);
    void dismiss();

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    Level m_level = Level::Info;
    QString m_message;
    bool m_visible = false;
};

class EmptyState : public QWidget
{
    Q_OBJECT

public:
    explicit EmptyState(QWidget *parent = nullptr);

    void setGlyph(const QString &glyph);
    void setTitle(const QString &title);
    void setHint(const QString &hint);

private:
    QLabel *m_glyph = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_hint = nullptr;
};

class NavRail : public QWidget
{
    Q_OBJECT

public:
    explicit NavRail(QWidget *parent = nullptr);

    void addItem(const QString &glyph, const QString &label);
    void setCurrentIndex(int index);
    int currentIndex() const { return m_current; }

    QSize sizeHint() const override;

signals:
    void currentChanged(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    bool event(QEvent *event) override;

private:
    struct Item
    {
        QString glyph;
        QString label;
    };

    int itemAt(const QPoint &pos) const;

    QVector<Item> m_items;
    int m_current = 0;
    int m_hover = -1;
    int m_rowHeight = 46;
};

class SegmentedControl : public QWidget
{
    Q_OBJECT

public:
    explicit SegmentedControl(QWidget *parent = nullptr);

    void setOptions(const QStringList &options);
    void setCurrentIndex(int index);
    int currentIndex() const { return m_current; }
    QString currentText() const;
    void setEnabledIndex(int index, bool enabled);

    QSize sizeHint() const override;

signals:
    void currentChanged(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    bool event(QEvent *event) override;

private:
    int indexAt(const QPoint &pos) const;

    QStringList m_options;
    QSet<int> m_disabled;
    int m_current = 0;
    int m_hover = -1;
    int m_segWidth = 86;
    int m_height = 34;
};

class CommandPreview : public QWidget
{
    Q_OBJECT

public:
    explicit CommandPreview(QWidget *parent = nullptr);

    void setArgv(const QStringList &argv);
    void clear();
    QString text() const { return m_text; }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString m_text;
};

class Console : public QWidget
{
    Q_OBJECT

public:
    explicit Console(QWidget *parent = nullptr);

    void appendLine(const QString &line);
    void appendBlock(const QString &text);
    void clear();

private:
    QPlainTextEdit *m_view = nullptr;
};

}
