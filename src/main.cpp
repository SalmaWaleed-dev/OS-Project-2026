#include "gui/MainWindow.h"
#include "gui/Theme.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QTimer>
using namespace nexora;
int main(int argc, char **argv) {
    QApplication app(argc,argv);
    QApplication::setApplicationName("Nexora");
    QApplication::setOrganizationName("NexoraTeam");
    registerMetaTypes();theme::applyTheme();
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({"ui-preview","Show a visual test fixture (home, setup, network, local).","page"});
    parser.addOption({"capture","Save the selected preview as a PNG and exit.","path"});
    parser.process(app);
    const bool preview=parser.isSet("ui-preview");
    if (parser.isSet("capture") && !preview) parser.showHelp(2);
    MainWindow w;
    if (preview) {
        const QStringList pages={"home","setup","network","local"};
        int page=pages.indexOf(parser.value("ui-preview"));
        if(page<0) parser.showHelp(2);
        w.resize(1440,810);
        w.preview(page==0?Page::Home:page==1?Page::Setup:Page::Chat,page==3?ChatSystem::Local:ChatSystem::Network);
    }
    w.show();
    if (parser.isSet("capture")) {
        QTimer::singleShot(380,&w,[&]{
            if (auto *focus=app.focusWidget()) focus->clearFocus();
            app.exit(w.grab().save(parser.value("capture"),"PNG")?0:1);
        });
    }
    return app.exec();
}
