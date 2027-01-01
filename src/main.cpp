#include "lang.h"
#include "mainwindow.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("discord-compressor");
    app.setApplicationDisplayName("Discord Compressor");
    app.setApplicationVersion(APP_VERSION);
    app.setDesktopFileName("discord-compressor");
    app.setWindowIcon(QIcon::fromTheme("discord-compressor", QIcon(":/discord-compressor.svg")));

    QCommandLineParser parser;
    parser.setApplicationDescription(L("Makes videos small enough for Discord.",
                                       "Réduit les vidéos pour qu'elles passent sur Discord."));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("videos", L("Videos to compress right away.", "Vidéos à compresser tout de suite."), "[videos...]");
    parser.process(app);

    MainWindow window;
    window.show();
    window.addFiles(parser.positionalArguments());
    return app.exec();
}
