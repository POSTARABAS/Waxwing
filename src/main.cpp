#include <QApplication>
#include <QStyleFactory>
#include <QStyleHints>

#include "core/migrate.h"
#include "mainwindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("Waxwing"));
    app.setOrganizationName(QStringLiteral("Waxwing"));
    app.setApplicationVersion(QStringLiteral("2.0"));
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));

    // Settings, playlists and themes from the app's previous name, copied once on first run.
    Migrate::fromPreviousName();

    Theme::loadFonts();
    app.setFont(Theme::font(14));
    Theme::load();
    Theme::apply();

    MainWindow w;
    w.show();
    w.openPaths(QCoreApplication::arguments().mid(1));   // "Open with..." support
    return app.exec();
}
