#include "AppConfig.h"

#include <QSettings>

namespace {
constexpr auto kOrg = "OptimusLock";
constexpr auto kApp = "OptimusLock";
} // namespace

AppConfig AppConfig::load()
{
    QSettings s(kOrg, kApp);
    AppConfig c;
    c.setupDone        = s.value(QStringLiteral("setupDone"), false).toBool();
    c.legalAccepted    = s.value(QStringLiteral("legalAccepted"), false).toBool();
    c.legalAcceptedAt  = s.value(QStringLiteral("legalAcceptedAt")).toString();
    c.role             = s.value(QStringLiteral("role")).toString();
    c.supabaseUrl      = s.value(QStringLiteral("supabaseUrl")).toString();
    c.supabaseAnonKey  = s.value(QStringLiteral("supabaseAnonKey")).toString();
    c.kurumKodu        = s.value(QStringLiteral("kurumKodu")).toString();
    c.kurumAdi         = s.value(QStringLiteral("kurumAdi")).toString();
    c.computerName     = s.value(QStringLiteral("computerName")).toString();
    c.deviceId         = s.value(QStringLiteral("deviceId")).toString();
    c.autoStart        = s.value(QStringLiteral("autoStart"), false).toBool();
    c.taskGuard        = s.value(QStringLiteral("taskGuard"), false).toBool();
    return c;
}

void AppConfig::save() const
{
    QSettings s(kOrg, kApp);
    s.setValue(QStringLiteral("setupDone"), setupDone);
    s.setValue(QStringLiteral("legalAccepted"), legalAccepted);
    s.setValue(QStringLiteral("legalAcceptedAt"), legalAcceptedAt);
    s.setValue(QStringLiteral("role"), role);
    s.setValue(QStringLiteral("supabaseUrl"), supabaseUrl);
    s.setValue(QStringLiteral("supabaseAnonKey"), supabaseAnonKey);
    s.setValue(QStringLiteral("kurumKodu"), kurumKodu);
    s.setValue(QStringLiteral("kurumAdi"), kurumAdi);
    s.setValue(QStringLiteral("computerName"), computerName);
    s.setValue(QStringLiteral("deviceId"), deviceId);
    s.setValue(QStringLiteral("autoStart"), autoStart);
    s.setValue(QStringLiteral("taskGuard"), taskGuard);
}

QString AppConfig::normalizedUrl() const
{
    QString u = supabaseUrl.trimmed();
    while (u.endsWith(QLatin1Char('/')))
        u.chop(1);
    return u;
}

bool AppConfig::hasCloudConfig() const
{
    return !normalizedUrl().isEmpty() && !supabaseAnonKey.trimmed().isEmpty();
}
