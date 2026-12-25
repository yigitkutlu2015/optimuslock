#pragma once

#include <QString>

// Uygulamanın yerel yapılandırması (QSettings ile saklanır).
class AppConfig {
public:
    bool setupDone = false;          // Kurulum sihirbazı tamamlandı mı?
    bool legalAccepted = false;      // KVKK + gizlilik + koşullar onaylandı mı?
    QString legalAcceptedAt;         // Onay zamanı (ISO)
    QString role;                    // "student" | "teacher"
    QString supabaseUrl;             // https://xxxx.supabase.co
    QString supabaseAnonKey;
    QString kurumKodu;               // çok kiracılık: okulun kodu (web kaydından)
    QString kurumAdi;                // kurum (okul) adı
    QString computerName;
    QString deviceId;                // devices tablosundaki id (boşsa heartbeat kaydeder)
    bool autoStart = false;
    bool taskGuard = false;          // Görev yöneticisi engeli

    static AppConfig load();
    void save() const;

    bool isTeacher() const { return role == QLatin1String("teacher"); }
    bool isStudent() const { return role == QLatin1String("student"); }
    QString normalizedUrl() const;   // sondaki / işaretlerini temizler
    bool hasCloudConfig() const;
};
