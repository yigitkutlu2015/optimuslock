#include <QApplication>
#include <QLocale>

#include "PanoWindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QLocale::setDefault(QLocale(QLocale::Turkish, QLocale::Turkey));
    app.setApplicationName(QStringLiteral("OptimusLock Pano"));
    app.setOrganizationName(QStringLiteral("OptimusLock"));

    PanoWindow pencere;
    pencere.show();
    return app.exec();
}
