#pragma once

#include <QString>

/// Yönetim programı yapılandırması (QSettings ile kalıcı).
/// Bağlantı bilgileri gömülü varsayılanlarla gelir; Ayarlar
/// sayfasından değiştirilebilir.
class AppConfig {
public:
    static AppConfig load();
    void save() const;

    QString url = QStringLiteral("https://pouwakodeprohcipguyr.supabase.co");
    QString key = QStringLiteral("sb_publishable_PYAfvJn45qwAhAULXfoOZQ_ii4u5FqB");
    QString kurumKodu; // boş = tek okul modu (filtre yok)
};
