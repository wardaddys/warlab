#include "gui/MainWindow.h"
#include "gui/Theme.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

static QString resolveProjectRoot()
{
    const QByteArray env = qgetenv("WARLAB_ROOT");
    if (!env.isEmpty())
        return QString::fromLocal8Bit(env);

    QDir d = QDir::current();
    for (int i = 0; i < 6; ++i) {
        if (QFileInfo::exists(d.filePath(QStringLiteral("CMakeLists.txt"))))
            return d.absolutePath();
        if (!d.cdUp())
            break;
    }

    const QString data =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(data);
    return data;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("warlab"));
    QApplication::setOrganizationName(QStringLiteral("warlab"));
    QApplication::setApplicationVersion(QStringLiteral(WL_VERSION));

    wl::theme::apply(app);

    wl::MainWindow w(resolveProjectRoot());
    w.show();

    return app.exec();
}
