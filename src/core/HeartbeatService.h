#pragma once

#include <QObject>
#include <QTimer>

#include <functional>

#include "app/AppConfig.h"

class SupabaseClient;

// Supabase'e düzenli "canlı" sinyali gönderir; cihaz kaydı yoksa otomatik oluşturur.
class HeartbeatService : public QObject {
    Q_OBJECT
public:
    HeartbeatService(SupabaseClient* api, AppConfig* cfg, QObject* parent = nullptr);

    // Her tikte ek alanlar (görev koruması, kilit, engel sayıları) bu sağlayıcıdan gelir.
    void setExtraFieldsProvider(std::function<QJsonObject()> provider);

    void start();
    void stop();

public slots:
    void tick();

signals:
    void deviceRegistered(const QString& deviceId);
    void heartbeatFailed(const QString& error);
    void heartbeatOk();

private:
    QJsonObject baseFields() const;

    SupabaseClient* m_api = nullptr;
    AppConfig* m_cfg = nullptr;
    QTimer m_timer;
    std::function<QJsonObject()> m_extra;
    bool m_busy = false;
};
