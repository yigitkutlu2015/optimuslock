#pragma once

#include <QString>

/// Dijital Pano yapılandırması (QSettings ile kalıcı).
/// Varsayılan bağlantı gömülüdür; ilk açılışta kurum kodu sorulur.
class AppConfig {
public:
    static AppConfig load();
    void save() const;

    QString url = QStringLiteral("https://pouwakodeprohcipguyr.supabase.co");
    QString key = QStringLiteral("sb_publishable_PYAfvJn45qwAhAULXfoOZQ_ii4u5FqB");
    QString kurumKodu;
};
