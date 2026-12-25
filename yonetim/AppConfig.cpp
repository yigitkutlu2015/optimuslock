#include "AppConfig.h"

#include <QSettings>

AppConfig AppConfig::load()
{
    QSettings s(QStringLiteral("OptimusLock"), QStringLiteral("Yonetim"));
    AppConfig c;
    c.url = s.value(QStringLiteral("url"), c.url).toString();
    c.key = s.value(QStringLiteral("key"), c.key).toString();
    c.kurumKodu = s.value(QStringLiteral("kurum"), c.kurumKodu).toString();
    return c;
}

void AppConfig::save() const
{
    QSettings s(QStringLiteral("OptimusLock"), QStringLiteral("Yonetim"));
    s.setValue(QStringLiteral("url"), url);
    s.setValue(QStringLiteral("key"), key);
    s.setValue(QStringLiteral("kurum"), kurumKodu);
}
