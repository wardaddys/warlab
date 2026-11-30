#pragma once

#include <QVector>
#include <QWidget>

class QStackedWidget;

namespace wl {

struct AppContext;
class NavRail;

class Shell : public QWidget
{
    Q_OBJECT

public:
    explicit Shell(AppContext *ctx, QWidget *parent = nullptr);

    QString currentTitle() const;
    int count() const { return m_titles.size(); }
    QStringList titles() const { return m_titles; }
    void selectIndex(int index);

signals:
    void pageChanged(const QString &title);

private:
    AppContext *m_ctx = nullptr;
    NavRail *m_rail = nullptr;
    QStackedWidget *m_stack = nullptr;
    QStringList m_titles;
};

}
