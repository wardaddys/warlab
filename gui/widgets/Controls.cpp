#include "gui/widgets/Controls.h"
#include "gui/Theme.h"

#include <QEvent>
#include <QFontMetrics>
#include <QHelpEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QToolTip>
#include <QVBoxLayout>

namespace wl {

Pill::Pill(QWidget *parent)
    : QWidget(parent)
    , m_dot(theme::idle())
{
    setMinimumHeight(34);
}

void Pill::setTitle(const QString &title)
{
    m_title = title;
    update();
    updateGeometry();
}

void Pill::setSubtitle(const QString &subtitle)
{
    m_subtitle = subtitle;
    update();
    updateGeometry();
}

void Pill::setDotColour(const QColor &c)
{
    m_dot = c;
    update();
}

QSize Pill::sizeHint() const
{
    const QFontMetrics fm(theme::uiFont(12, QFont::DemiBold));
    const int w = 22 + fm.horizontalAdvance(m_title + QLatin1Char(' ') + m_subtitle) + 20;
    return QSize(qMax(96, w), 34);
}

void Pill::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF r = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.addRoundedRect(r, height() / 2.0, height() / 2.0);
    p.fillPath(path, theme::bgCard());
    p.setPen(QPen(theme::hairline(), 1));
    p.drawPath(path);

    const int cy = height() / 2;
    p.setBrush(m_dot);
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(14, cy), 4, 4);

    p.setPen(theme::textPrimary());
    p.setFont(theme::uiFont(12, QFont::DemiBold));
    const QFontMetrics fm(p.font());
    const int tx = 26;
    p.drawText(QPoint(tx, cy + fm.ascent() / 2 - 1), m_title);
    const int titleW = fm.horizontalAdvance(m_title);

    p.setPen(theme::textSecondary());
    p.setFont(theme::uiFont(12));
    p.drawText(QPoint(tx + titleW + 7, cy + fm.ascent() / 2 - 1), m_subtitle);
}

BannerBar::BannerBar(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setVisible(false);
}

void BannerBar::show(Level level, const QString &message)
{
    m_level = level;
    m_message = message;
    m_visible = true;
    setVisible(true);
    update();
}

void BannerBar::dismiss()
{
    m_visible = false;
    setVisible(false);
}

QSize BannerBar::sizeHint() const
{
    return QSize(0, 40);
}

void BannerBar::paintEvent(QPaintEvent *)
{
    if (!m_visible)
        return;

    QColor accent;
    switch (m_level) {
    case Level::Info:    accent = theme::info();    break;
    case Level::Warning: accent = theme::warning(); break;
    case Level::Error:   accent = theme::danger();  break;
    case Level::Success: accent = theme::success(); break;
    }

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.addRoundedRect(r, theme::radiusControl(), theme::radiusControl());

    QColor fill = accent;
    fill.setAlpha(28);
    p.fillPath(path, fill);
    p.setPen(QPen(QColor(accent.red(), accent.green(), accent.blue(), 120), 1));
    p.drawPath(path);

    p.fillRect(QRectF(r.left(), r.top(), 3, r.height()), accent);

    p.setPen(theme::textPrimary());
    p.setFont(theme::uiFont(13));
    p.drawText(rect().adjusted(16, 0, -12, 0), Qt::AlignVCenter | Qt::AlignLeft, m_message);
}

EmptyState::EmptyState(QWidget *parent)
    : QWidget(parent)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(24, 24, 24, 24);
    outer->addStretch(1);

    m_glyph = new QLabel(QStringLiteral("◇"), this);
    m_glyph->setAlignment(Qt::AlignCenter);
    QFont gf = theme::uiFont(44, QFont::Light, true);
    m_glyph->setFont(gf);
    m_glyph->setStyleSheet(QStringLiteral("color: #3A414C;"));

    m_title = new QLabel(this);
    m_title->setAlignment(Qt::AlignCenter);
    m_title->setFont(theme::uiFont(18, QFont::DemiBold, true));
    m_title->setStyleSheet(QStringLiteral("color: #A3AAB5;"));

    m_hint = new QLabel(this);
    m_hint->setAlignment(Qt::AlignCenter);
    m_hint->setWordWrap(true);
    m_hint->setFont(theme::uiFont(13));
    m_hint->setStyleSheet(QStringLiteral("color: #6E7681;"));

    outer->addWidget(m_glyph);
    outer->addSpacing(10);
    outer->addWidget(m_title);
    outer->addSpacing(4);
    outer->addWidget(m_hint);
    outer->addStretch(1);
}

void EmptyState::setGlyph(const QString &glyph) { m_glyph->setText(glyph); }
void EmptyState::setTitle(const QString &title) { m_title->setText(title); }
void EmptyState::setHint(const QString &hint)   { m_hint->setText(hint); }

NavRail::NavRail(QWidget *parent)
    : QWidget(parent)
{
    setFixedWidth(224);
    setMouseTracking(true);
    setAttribute(Qt::WA_Hover, true);
}

void NavRail::addItem(const QString &glyph, const QString &label)
{
    m_items.push_back({glyph, label});
    update();
    updateGeometry();
}

void NavRail::setCurrentIndex(int index)
{
    if (index < 0 || index >= m_items.size() || index == m_current)
        return;
    m_current = index;
    update();
    emit currentChanged(m_current);
}

QSize NavRail::sizeHint() const
{
    return QSize(224, 24 + m_items.size() * m_rowHeight);
}

int NavRail::itemAt(const QPoint &pos) const
{
    const int top = 12;
    if (pos.y() < top)
        return -1;
    const int idx = (pos.y() - top) / m_rowHeight;
    return (idx >= 0 && idx < m_items.size()) ? idx : -1;
}

void NavRail::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), theme::bgElevated());
    p.setPen(QPen(theme::hairline(), 1));
    p.drawLine(width() - 1, 0, width() - 1, height());

    const int top = 12;
    for (int i = 0; i < m_items.size(); ++i) {
        const QRect row(8, top + i * m_rowHeight, width() - 16, m_rowHeight - 6);
        const bool selected = (i == m_current);
        const bool hover = (i == m_hover);

        if (selected || hover) {
            QPainterPath path;
            path.addRoundedRect(row, theme::radiusControl(), theme::radiusControl());
            p.fillPath(path, selected ? theme::accentSoft()
                                      : QColor(255, 255, 255, 12));
        }
        if (selected) {
            QPainterPath cap;
            cap.addRoundedRect(QRectF(row.left(), row.top() + 9, 3, row.height() - 18), 1.5, 1.5);
            p.fillPath(cap, theme::accent());
        }

        const QColor fg = selected ? theme::textPrimary()
                                   : (hover ? theme::textPrimary() : theme::textSecondary());
        p.setPen(selected ? theme::accent() : fg);
        p.setFont(theme::uiFont(16, QFont::Normal, true));
        p.drawText(QRect(row.left() + 14, row.top(), 24, row.height()),
                   Qt::AlignVCenter | Qt::AlignLeft, m_items[i].glyph);
        p.setPen(fg);
        p.setFont(theme::uiFont(13, selected ? QFont::DemiBold : QFont::Normal));
        p.drawText(QRect(row.left() + 44, row.top(), row.width() - 50, row.height()),
                   Qt::AlignVCenter | Qt::AlignLeft, m_items[i].label);
    }
}

void NavRail::mousePressEvent(QMouseEvent *event)
{
    const int idx = itemAt(event->pos());
    if (idx >= 0)
        setCurrentIndex(idx);
    QWidget::mousePressEvent(event);
}

bool NavRail::event(QEvent *e)
{
    if (e->type() == QEvent::HoverMove) {
        const auto *he = static_cast<QHoverEvent *>(e);
        const int idx = itemAt(he->position().toPoint());
        if (idx != m_hover) {
            m_hover = idx;
            update();
        }
    } else if (e->type() == QEvent::HoverLeave) {
        m_hover = -1;
        update();
    }
    return QWidget::event(e);
}

SegmentedControl::SegmentedControl(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_Hover, true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
}

void SegmentedControl::setOptions(const QStringList &options)
{
    m_options = options;
    if (m_current >= m_options.size())
        m_current = 0;

    QFontMetrics fm(theme::uiFont(13, QFont::DemiBold));
    int w = 64;
    for (const QString &o : options)
        w = qMax(w, fm.horizontalAdvance(o) + 26);
    m_segWidth = w;
    updateGeometry();
    update();
}

void SegmentedControl::setCurrentIndex(int index)
{
    if (index < 0 || index >= m_options.size() || index == m_current)
        return;
    m_current = index;
    update();
    emit currentChanged(index);
}

QString SegmentedControl::currentText() const
{
    return (m_current >= 0 && m_current < m_options.size()) ? m_options.at(m_current) : QString();
}

void SegmentedControl::setEnabledIndex(int index, bool enabled)
{
    if (enabled)
        m_disabled.remove(index);
    else
        m_disabled.insert(index);
    update();
}

QSize SegmentedControl::sizeHint() const
{
    return QSize(m_segWidth * qMax(1, m_options.size()) + 4, m_height);
}

int SegmentedControl::indexAt(const QPoint &pos) const
{
    if (m_options.isEmpty())
        return -1;
    const int i = (pos.x() - 2) / m_segWidth;
    return (i >= 0 && i < m_options.size()) ? i : -1;
}

void SegmentedControl::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF track = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath bg;
    bg.addRoundedRect(track, theme::radiusControl(), theme::radiusControl());
    p.fillPath(bg, theme::bgInset());
    p.setPen(QPen(theme::hairline(), 1));
    p.drawPath(bg);

    for (int i = 0; i < m_options.size(); ++i) {
        const QRectF seg(2 + i * m_segWidth, 2, m_segWidth, height() - 4);
        const bool selected = i == m_current;
        const bool disabled = m_disabled.contains(i);
        if (selected) {
            QPainterPath sp;
            sp.addRoundedRect(seg.adjusted(1, 1, -1, -1), 8, 8);
            p.fillPath(sp, theme::accent());
        } else if (i == m_hover && !disabled) {
            QPainterPath sp;
            sp.addRoundedRect(seg.adjusted(1, 1, -1, -1), 8, 8);
            p.fillPath(sp, QColor(255, 255, 255, 14));
        }
        QColor fg = selected ? QColor(0xFF, 0xFF, 0xFF)
                             : (disabled ? theme::textTertiary() : theme::textSecondary());
        p.setPen(fg);
        p.setFont(theme::uiFont(13, selected ? QFont::DemiBold : QFont::Normal));
        p.drawText(seg, Qt::AlignCenter, m_options.value(i));
    }
}

void SegmentedControl::mousePressEvent(QMouseEvent *e)
{
    const int i = indexAt(e->pos());
    if (i >= 0 && !m_disabled.contains(i))
        setCurrentIndex(i);
}

bool SegmentedControl::event(QEvent *e)
{
    if (e->type() == QEvent::HoverMove) {
        const int i = indexAt(static_cast<QHoverEvent *>(e)->position().toPoint());
        if (i != m_hover) { m_hover = i; update(); }
    } else if (e->type() == QEvent::HoverLeave) {
        m_hover = -1; update();
    }
    return QWidget::event(e);
}

CommandPreview::CommandPreview(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(52);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    m_text = QStringLiteral("— no command —");
}

void CommandPreview::setArgv(const QStringList &argv)
{
    QStringList quoted;
    for (const QString &a : argv)
        quoted << (a.contains(QLatin1Char(' ')) ? QStringLiteral("'%1'").arg(a) : a);
    m_text = quoted.isEmpty() ? QStringLiteral("— no command —") : quoted.join(QLatin1Char(' '));
    updateGeometry();
    update();
}

void CommandPreview::clear()
{
    m_text = QStringLiteral("— no command —");
    update();
}

void CommandPreview::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath path;
    path.addRoundedRect(r, theme::radiusControl(), theme::radiusControl());
    p.fillPath(path, theme::bgInset());
    p.setPen(QPen(theme::hairline(), 1));
    p.drawPath(path);

    p.setPen(theme::info());
    p.setFont(theme::monoFont(12));
    const QRectF text = r.adjusted(12, 9, -12, -9);
    p.drawText(text, Qt::AlignTop | Qt::AlignLeft | Qt::TextWordWrap, m_text);
}

Console::Console(QWidget *parent)
    : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    m_view = new QPlainTextEdit(this);
    m_view->setReadOnly(true);
    m_view->setFont(theme::monoFont(12));
    m_view->setMaximumBlockCount(2000);
    m_view->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_view->setFrameShape(QFrame::NoFrame);
    m_view->setStyleSheet(QStringLiteral(
        "QPlainTextEdit { background:#0D0F13; color:#C8CDD6;"
        "border:1px solid rgba(255,255,255,0.06); border-radius:10px; padding:8px; }"));
    m_view->setPlaceholderText(QStringLiteral("Output appears here."));
    v->addWidget(m_view);
}

void Console::appendLine(const QString &line)
{
    m_view->appendPlainText(line);
    m_view->verticalScrollBar()->setValue(m_view->verticalScrollBar()->maximum());
}

void Console::appendBlock(const QString &text)
{
    const QString t = text;
    const QStringList lines = t.split(QLatin1Char('\n'));
    for (const QString &l : lines) {
        if (!l.trimmed().isEmpty())
            m_view->appendPlainText(l);
    }
    m_view->verticalScrollBar()->setValue(m_view->verticalScrollBar()->maximum());
}

void Console::clear()
{
    m_view->clear();
}

}
