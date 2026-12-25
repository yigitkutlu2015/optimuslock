#include <QApplication>
#include <QLocale>

#include "YonetimWindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QLocale::setDefault(QLocale(QLocale::Turkish, QLocale::Turkey));
    app.setApplicationName(QStringLiteral("OptimusLock Yönetim"));
    app.setOrganizationName(QStringLiteral("OptimusLock"));

    YonetimWindow pencere;
    pencere.show();
    return app.exec();
}
