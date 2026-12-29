#include "HashInat0r.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("HashInat0r");
    a.setOrganizationName("GrafSauger");
    a.setApplicationVersion("1.0");
    a.setWindowIcon(QIcon(":/icon.png"));

    QCommandLineParser parser;
    parser.setApplicationDescription("Multi-Algorithmus Checksum & Hash Tool");
    parser.addHelpOption();
    parser.addPositionalArgument("file", "Optionaler Dateipfad zum direkten Laden.");
    parser.addPositionalArgument("algorithm", "Optionaler Algorithmus für direkten Start.");
    parser.process(a);

    HashInat0r w;
    w.show();

    const QStringList args = parser.positionalArguments();
    if (!args.isEmpty()) {
        const QString filePath = args.first();
        const QString singleAlgo = args.size() > 1 ? args.at(1) : QString();

        if (QFileInfo::exists(filePath)) {
            w.openFileFromExternal(filePath, singleAlgo);
        }
    }

    return a.exec();
}

