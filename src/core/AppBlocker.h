#pragma once

#include <QObject>
#include <QSet>
#include <QStringList>
#include <QTimer>

#include <functional>

class SupabaseClient;

// Supabase'teki uygulama engelleme listesini çeker, çalışan süreçleri tarar ve eşleşenleri durdurur.
// Görev yöneticisi koruması açıkken görev yöneticisi benzeri araçlar da kapatılır.
class AppBlocker : public QObject {
    Q_OBJECT
public:
    using TaskGuardProvider = std::function<bool()>;

    AppBlocker(SupabaseClient* api, TaskGuardProvider taskGuardEnabled, QObject* parent = nullptr);

    void start();       // listeyi çeker + tarayıcıları başlatır
    void refreshNow();  // komutla anında yeniden çeker
    void setKurumKodu(const QString& kod) { m_kurumKodu = kod; }

    int blockedCount() const { return m_names.size(); }
    int killedCount() const { return m_killed; }

signals:
    void listChanged(int count);
    void processBlocked(const QString& name);

private:
    void fetchList();
    void scan();
    void setNames(const QStringList& list);

    SupabaseClient* m_api = nullptr;
    TaskGuardProvider m_taskGuard;
    QString m_kurumKodu;             // çok kiracılık filtresi (boşsa tümü)
    QSet<QString> m_names; // küçük harfe çevrilmiş, hem "x" hem "x.exe" biçimleri
    QTimer m_scanTimer;
    QTimer m_fetchTimer;
    int m_killed = 0;
    bool m_busy = false;
};
