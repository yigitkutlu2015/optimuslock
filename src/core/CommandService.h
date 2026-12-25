#pragma once

#include <QObject>
#include <QTimer>

#include <functional>

#include "supabase/Models.h"

class SupabaseClient;

// Supabase'ten bu cihaza gelen komutları çeker ve yürütür.
class CommandService : public QObject {
    Q_OBJECT
public:
    using Executor         = std::function<QString(const Command&)>; // hata metni boşsa başarılı
    using DeviceIdProvider = std::function<QString()>;

    CommandService(SupabaseClient* api, DeviceIdProvider deviceId, Executor executor,
                   QObject* parent = nullptr);

    void start(int intervalMs = 4000);
    void setKurumKodu(const QString& kod) { m_kurumKodu = kod; }

public slots:
    void pollNow();

private:
    void poll();

    SupabaseClient* m_api = nullptr;
    DeviceIdProvider m_deviceId;
    Executor m_executor;
    QString m_kurumKodu;             // broadcast komutları filtresi (boşsa tümü)
    QTimer m_timer;
    bool m_busy = false;
};
