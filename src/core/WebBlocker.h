#pragma once

#include <QObject>
#include <QStringList>
#include <QTimer>

class SupabaseClient;

// Supabase'teki web engelleme listesini çeker ve hosts dosyasına uygular.
class WebBlocker : public QObject {
    Q_OBJECT
public:
    explicit WebBlocker(SupabaseClient* api, QObject* parent = nullptr);

    void start();       // önbellekteki listeyi uygular + periyodik yeniler
    void refreshNow();  // komutla anında yeniden çeker
    void setKurumKodu(const QString& kod) { m_kurumKodu = kod; }

    int appliedCount() const { return m_applied.size(); }
    bool lastApplyOk() const { return m_lastOk; }

signals:
    void appliedChanged(int count, bool ok);

private:
    void fetch(bool force);
    void applyDomains(const QStringList& domains, bool force);

    SupabaseClient* m_api = nullptr;
    QString m_kurumKodu;             // çok kiracılık filtresi (boşsa tümü)
    QTimer m_timer;
    QStringList m_applied;   // şu an dosyada olan
    QStringList m_lastTried; // en son denenen (başarısız olsa bile tekrarlamamak için)
    bool m_lastOk = true;
    bool m_busy = false;
};
