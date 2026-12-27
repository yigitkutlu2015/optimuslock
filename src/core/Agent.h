#pragma once

#include <QObject>
#include <QTimer>

#include <functional>

#include "app/AppConfig.h"
#include "supabase/Models.h"
#include "supabase/SupabaseClient.h"

class AppBlocker;
class CommandService;
class FileShareService;
class HeartbeatService;
class LockController;
class ScreenStreamer;
class ShareScreen;
class TaskGuard;
class WebBlocker;

// Tüm uygulamanın merkezi: servisleri kurar, Supabase akışlarını yönetir.
class Agent : public QObject {
    Q_OBJECT
public:
    explicit Agent(const AppConfig& cfg, QObject* parent = nullptr);
    ~Agent() override;

    void start();

    // Öğretmen ekranının anlık yenilemesi
    void refreshTeacherData();

    SupabaseClient* api() const { return m_api; }
    const AppConfig& config() const { return m_cfg; }
    bool isTeacher() const { return m_cfg.isTeacher(); }

    LockController* lockController() const { return m_lock; }
    TaskGuard* taskGuard() const { return m_taskGuard; }
    WebBlocker* webBlocker() const { return m_webBlocker; }
    AppBlocker* appBlocker() const { return m_appBlocker; }
    FileShareService* fileShares() const { return m_fileShare; }
    ScreenStreamer* screenStreamer() const { return m_streamer; }

    // --- Öğretmen işlemleri ---
    void fetchDevices(std::function<void(bool, const QList<Device>&, const QString&)> cb);
    void fetchCommandLog(std::function<void(bool, const QList<Command>&, const QString&)> cb);
    void fetchBlocklist(const QString& kind,
                        std::function<void(bool, const QList<BlockEntry>&, const QString&)> cb);

    // targetDeviceId boş ise tüm cihazlara (broadcast)
    void sendCommand(const QString& targetDeviceId, const QString& type,
                     const QJsonObject& payload, const SupabaseClient::Callback& cb);
    void addBlockEntry(const QString& kind, const QString& value, const SupabaseClient::Callback& cb);
    void removeBlockEntry(const QString& id, const SupabaseClient::Callback& cb);
    void sendFile(const QString& filePath, const QString& targetDeviceId,
                  const SupabaseClient::Callback& cb);
    void reloadTargets(const QString& targetDeviceId);

signals:
    void devicesUpdated(const QList<Device>& devices);
    void commandLogUpdated(const QList<Command>& commands);
    void notification(const QString& title, const QString& message);
    void cloudError(const QString& error);
    void connectionChanged(bool connected);

private:
    QJsonObject heartbeatExtra() const;

    AppConfig m_cfg;
    SupabaseClient* m_api = nullptr;
    HeartbeatService* m_heartbeat = nullptr;
    CommandService* m_commands = nullptr;
    WebBlocker* m_webBlocker = nullptr;
    AppBlocker* m_appBlocker = nullptr;
    TaskGuard* m_taskGuard = nullptr;
    FileShareService* m_fileShare = nullptr;
    LockController* m_lock = nullptr;
    ScreenStreamer* m_streamer = nullptr;
    ShareScreen* m_share = nullptr;   // öğrenci: öğretmen ekranı paylaşım penceresi
    QTimer m_teacherTimer;
    bool m_fetching = false;
};
