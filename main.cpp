// NOVEXA - Android emulator manager. Developer: Fahim Yaqoobi (fahim-yaqoobi.ir)
#include <QApplication>
#include <QFont>
#include "ui/MainWindow.h"

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName("NOVEXA");
    app.setOrganizationName("FahimYaqoobi");
    app.setStyle("Fusion");                       // base for the custom glass theme
    QFont f;
    f.setFamilies({"Vazirmatn", "Segoe UI", "Tahoma"});
    f.setPointSize(10);
    app.setFont(f);
    MainWindow w;
    w.show();
    return app.exec();
}
