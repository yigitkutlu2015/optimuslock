#include "Agent.h"

#include "core/AppBlocker.h"
#include "core/CommandService.h"
#include "core/FileShareService.h"
#include "core/HeartbeatService.h"
#include "core/LockController.h"
#include "core/TaskGuard.h"
#include "core/WebBlocker.h"
#include "platform/Platform.h"
#include "stream/ScreenStreamer.h"
#include "ui/ShareScreen.h"

#include <QDateTime>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QPixmap>
#include <QScreen>
#include <QStandardPaths>
#include <QUrl>

Agent::Agent(const AppConfig& cfg, QObject* parent)
    : QObject(parent)
    , m_cfg(cfg)
{
    m_api = new SupabaseClient(m_cfg.normalizedUrl(), m_cfg.supabaseAnonKey, this);

    m_taskGuard = new TaskGuard(&m_cfg, this);
    m_lock = new LockController(m_cfg.computerName, m_taskGuard, this);
    m_webBlocker = new WebBlocker(m_api, this);
    m_appBlocker = new AppBlocker(m_api, [this]() { return m_taskGuard->isEnabled(); }, this);
    m_fileShare = new FileShareService(m_api, m_cfg.deviceId, this);
    m_streamer = new ScreenStreamer([this] { return m_cfg.deviceId; }, this);

    // Çok kiracılık: tüm servisler yalnızca bu kurumun verisini görür
    m_webBlocker->setKurumKodu(m_cfg.kurumKodu);
    m_appBlocker->setKurumKodu(m_cfg.kurumKodu);
    m_fileShare->setKurumKodu(m_cfg.kurumKodu);

    m_heartbeat = new HeartbeatService(m_api, &m_cfg, this);
    m_heartbeat->setExtraFieldsProvider([this]() { return heartbeatExtra(); });
    connect(m_heartbeat, &HeartbeatService::deviceRegistered, this,
            [this](const QString& id) {
                m_cfg.deviceId = id;
                m_fileShare->setMyDeviceId(id);
                emit notification(QStringLiteral("OptimusLock"),
                                  QStringLiteral("Cihaz kaydı tamamlandı."));
            });
    connect(m_heartbeat, &HeartbeatService::heartbeatFailed, this, [this](const QString& err) {
        emit cloudError(err);
        emit connectionChanged(false);
    });
    connect(m_heartbeat, &HeartbeatService::heartbeatOk, this, [this]() {
        emit connectionChanged(true);
    });

    if (m_cfg.isStudent()) {
        m_commands = new CommandService(
            m_api, [this]() { return m_cfg.deviceId; },
            [this](const Command& c) -> QString {
                const QJsonObject p = c.payload;
                if (c.type == QLatin1String("lock")) {
                    m_lock->lock(p.value(QLatin1String("message")).toString());
                    return {};
                }
                if (c.type == QLatin1String("unlock")) {
                    m_lock->unlock();
                    return {};
                }
                if (c.type == QLatin1String("taskguard")) {
                    m_taskGuard->setEnabled(p.value(QLatin1String("enabled")).toBool());
                    return {};
                }
                if (c.type == QLatin1String("reload")) {
                    m_webBlocker->refreshNow();
                    m_appBlocker->refreshNow();
                    return {};
                }
                if (c.type == QLatin1String("send_file")) {
                    m_fileShare->download(p.value(QLatin1String("path")).toString(),
                                          p.value(QLatin1String("name")).toString());
                    return {};
                }
                if (c.type == QLatin1String("message")) {
                    emit notification(p.value(QLatin1String("title"))
                                              .toString(QStringLiteral("OptimusLock")),
                                      p.value(QLatin1String("message")).toString());
                    return {};
                }

                // --- Yeni uzaktan işlemler (öğretmen arayüzündeki tuşlar) ---
                auto plat = [](bool ok, const QString& err) -> QString {
                    if (ok)
                        return {};
                    return err.isEmpty() ? QStringLiteral("İşlem başarısız.") : err;
                };

                if (c.type == QLatin1String("shutdown")) {
                    QString err;
                    return plat(Platform::shutdownComputer(&err), err);
                }
                if (c.type == QLatin1String("restart")) {
                    QString err;
                    return plat(Platform::restartComputer(&err), err);
                }
                if (c.type == QLatin1String("logoff")) {
                    QString err;
                    return plat(Platform::logoffUser(&err), err);
                }
                if (c.type == QLatin1String("volume_up")) {
                    QString err;
                    return plat(Platform::volumeStep(+5, &err), err);
                }
                if (c.type == QLatin1String("volume_down")) {
                    QString err;
                    return plat(Platform::volumeStep(-5, &err), err);
                }
                if (c.type == QLatin1String("mute")) {
                    QString err;
                    return plat(Platform::setMute(p.value(QLatin1String("enabled")).toBool(true),
                                                  &err),
                                err);
                }
                if (c.type == QLatin1String("screenshot")) {
                    QScreen* screen = QGuiApplication::primaryScreen();
                    if (!screen)
                        return QStringLiteral("Ekran bulunamadı.");
                    const QString dir =
                        QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
                    if (dir.isEmpty())
                        return QStringLiteral("Masaüstü klasörü bulunamadı.");
                    QDir().mkpath(dir);
                    const QString path =
                        dir + QStringLiteral("/OptimusLock-Ekran-%1.png")
                                  .arg(QDateTime::currentDateTime().toString(
                                      QStringLiteral("yyyyMMdd-hhmmss")));
                    const QPixmap shot = screen->grabWindow(0);
                    if (shot.isNull() || !shot.save(path, "PNG"))
                        return QStringLiteral("Ekran görüntüsü kaydedilemedi.");
                    qInfo() << "Ekran görüntüsü:" << path;
                    return {};
                }
                if (c.type == QLatin1String("open_path")) {
                    const QString raw = p.value(QLatin1String("path")).toString().trimmed();
                    if (raw.isEmpty())
                        return QStringLiteral("Açılacak yol boş.");
                    const QUrl url =
                        raw.contains(QLatin1String("://")) ? QUrl(raw) : QUrl::fromLocalFile(raw);
                    if (!QDesktopServices::openUrl(url))
                        return QStringLiteral("Açılamadı: %1").arg(raw);
                    return {};
                }
                if (c.type == QLatin1String("kill_task")) {
                    const QString name =
                        p.value(QLatin1String("name")).toString().trimmed();
                    if (name.isEmpty())
                        return QStringLiteral("Süreç adı boş.");
                    int killed = 0;
                    QString lastErr;
                    const auto procs = Platform::runningProcesses();
                    for (const Platform::ProcessInfo& proc : procs) {
                        if (proc.name.compare(name, Qt::CaseInsensitive) != 0)
                            continue;
                        QString err;
                        if (Platform::killProcess(proc.pid, &err))
                            ++killed;
                        else
                            lastErr = err;
                    }
                    if (killed == 0) {
                        return lastErr.isEmpty()
                                   ? QStringLiteral("Süreç bulunamadı: %1").arg(name)
                                   : lastErr;
                    }
                    qInfo() << "Görev sonlandırıldı:" << name << "x" << killed;
                    return {};
                }
                if (c.type == QLatin1String("autostart")) {
                    QString err;
                    return plat(Platform::setAutoStart(
                                    p.value(QLatin1String("enabled")).toBool(), &err),
                                err);
                }
                if (c.type == QLatin1String("desktop_shortcut")) {
                    QString err;
                    return plat(Platform::createDesktopShortcut(&err), err);
                }
                if (c.type == QLatin1String("screen_share")) {
                    const bool on = p.value(QLatin1String("enabled")).toBool(true);
                    if (on) {
                        const QString ip =
                            p.value(QLatin1String("teacher_ip")).toString().trimmed();
                        if (ip.isEmpty())
                            return QStringLiteral("Öğretmen IP adresi komutta yok.");
                        if (!m_share) {
                            const quint16 port = static_cast<quint16>(
                                p.value(QLatin1String("port")).toInt(ScreenStreamer::kPort));
                            m_share = new ShareScreen(
                                ip, p.value(QLatin1String("teacher_id")).toString(), port);
                            m_share->present();
                            // Kilit ekranındaki gibi: kısayollar, görev yöneticisi ve
                            // sistem komutları paylaşım süresince devre dışı
                            Platform::setPowerInhibit(true);
                            Platform::setLockdownPolicies(true);
                            Platform::setTaskGuard(true);
                            qInfo() << "Ekran paylaşımı açıldı:" << ip;
                        } else {
                            m_share->present();
                        }
                    } else if (m_share) {
                        delete m_share;
                        m_share = nullptr;
                        Platform::setPowerInhibit(false);
                        Platform::setLockdownPolicies(false);
                        Platform::setTaskGuard(m_taskGuard->isEnabled());
                        qInfo() << "Ekran paylaşımı kapatıldı.";
                    }
                    return {};
                }

                return QStringLiteral("Bilinmeyen komut: %1").arg(c.type);
            },
            this);
    }

    if (m_commands)
        m_commands->setKurumKodu(m_cfg.kurumKodu);

    m_teacherTimer.setInterval(5000);
    connect(&m_teacherTimer, &QTimer::timeout, this, &Agent::refreshTeacherData);
}

void Agent::refreshTeacherData()
{
    if (!isTeacher() || m_fetching)
        return;
    m_fetching = true;
    fetchDevices([this](bool ok, const QList<Device>& devices, const QString& err) {
        m_fetching = false;
        if (ok)
            emit devicesUpdated(devices);
        else
            emit cloudError(err);
    });
    fetchCommandLog([this](bool ok, const QList<Command>& commands, const QString& err) {
        if (ok)
            emit commandLogUpdated(commands);
        else
            emit cloudError(err);
    });
}

Agent::~Agent()
{
    delete m_share;
    m_share = nullptr;
}

QJsonObject Agent::heartbeatExtra() const
{
    QJsonObject o;
    o.insert(QStringLiteral("task_guard"), m_taskGuard && m_taskGuard->isEnabled());
    o.insert(QStringLiteral("locked"), m_lock && m_lock->isLocked());
    o.insert(QStringLiteral("web_block_count"),
             m_webBlocker ? m_webBlocker->appliedCount() : 0);
    o.insert(QStringLiteral("app_block_count"), m_appBlocker ? m_appBlocker->blockedCount() : 0);
    return o;
}

void Agent::start()
{
    m_heartbeat->start();

    // Ekran yayın sunucusu (canlı izleme) — her iki rolde de çalışır
    {
        QString vncError;
        if (!m_streamer->start(&vncError))
            qWarning() << "Ekran yayın sunucusu başlatılamadı:" << vncError;
    }

    if (m_cfg.isStudent()) {
        // Öğrenci: görev koruması yapılandırmaya göre + komutlar + engeller
        Platform::setTaskGuard(m_cfg.taskGuard);
        m_commands->start();
        m_webBlocker->start();
        m_appBlocker->start();
    } else {
        m_teacherTimer.start();
        QTimer::singleShot(0, this, &Agent::refreshTeacherData);
    }
}

void Agent::fetchDevices(std::function<void(bool, const QList<Device>&, const QString&)> cb)
{
    QString path = QStringLiteral("devices?select=*&order=last_seen.desc&limit=500");
    if (!m_cfg.kurumKodu.isEmpty())
        path += QStringLiteral("&kurum_kodu=eq.%1").arg(m_cfg.kurumKodu);
    m_api->get(path,
               [cb](bool ok, const QJsonDocument& doc, const QString& err) {
                   if (!ok) {
                       cb(false, {}, err);
                       return;
                   }
                   cb(true, Device::listFrom(doc), QString());
               });
}

void Agent::fetchCommandLog(std::function<void(bool, const QList<Command>&, const QString&)> cb)
{
    QString path = QStringLiteral("commands?select=*&order=created_at.desc&limit=30");
    if (!m_cfg.kurumKodu.isEmpty())
        path += QStringLiteral("&kurum_kodu=eq.%1").arg(m_cfg.kurumKodu);
    m_api->get(path,
               [cb](bool ok, const QJsonDocument& doc, const QString& err) {
                   if (!ok) {
                       cb(false, {}, err);
                       return;
                   }
                   cb(true, Command::listFrom(doc), QString());
               });
}

void Agent::fetchBlocklist(const QString& kind,
                           std::function<void(bool, const QList<BlockEntry>&, const QString&)> cb)
{
    QString path =
        QStringLiteral("blocklist?kind=eq.%1&order=created_at.desc&limit=500").arg(kind);
    if (!m_cfg.kurumKodu.isEmpty())
        path += QStringLiteral("&kurum_kodu=eq.%1").arg(m_cfg.kurumKodu);
    m_api->get(path, [cb](bool ok, const QJsonDocument& doc, const QString& err) {
        if (!ok) {
            cb(false, {}, err);
            return;
        }
        cb(true, BlockEntry::listFrom(doc), QString());
    });
}

void Agent::sendCommand(const QString& targetDeviceId, const QString& type,
                        const QJsonObject& payload, const SupabaseClient::Callback& cb)
{
    QJsonObject cmd;
    cmd.insert(QStringLiteral("type"), type);
    cmd.insert(QStringLiteral("payload"), payload);
    if (!targetDeviceId.isEmpty())
        cmd.insert(QStringLiteral("device_id"), targetDeviceId);
    if (!m_cfg.deviceId.isEmpty())
        cmd.insert(QStringLiteral("created_by"), m_cfg.deviceId);
    if (!m_cfg.kurumKodu.isEmpty())
        cmd.insert(QStringLiteral("kurum_kodu"), m_cfg.kurumKodu);
    m_api->post(QStringLiteral("commands"), QJsonDocument(cmd), cb);
}

void Agent::addBlockEntry(const QString& kind, const QString& value,
                          const SupabaseClient::Callback& cb)
{
    QJsonObject row;
    row.insert(QStringLiteral("kind"), kind);
    row.insert(QStringLiteral("value"), value.trimmed().toLower());
    row.insert(QStringLiteral("enabled"), true);
    if (!m_cfg.deviceId.isEmpty())
        row.insert(QStringLiteral("created_by"), m_cfg.deviceId);
    if (!m_cfg.kurumKodu.isEmpty())
        row.insert(QStringLiteral("kurum_kodu"), m_cfg.kurumKodu);
    m_api->post(QStringLiteral("blocklist"), QJsonDocument(row), cb);
}

void Agent::removeBlockEntry(const QString& id, const SupabaseClient::Callback& cb)
{
    m_api->del(QStringLiteral("blocklist?id=eq.%1").arg(id), cb);
}

void Agent::sendFile(const QString& filePath, const QString& targetDeviceId,
                     const SupabaseClient::Callback& cb)
{
    m_fileShare->sendFile(filePath, targetDeviceId, cb);
}

void Agent::reloadTargets(const QString& targetDeviceId)
{
    sendCommand(targetDeviceId, QStringLiteral("reload"), QJsonObject{},
                [](bool ok, const QJsonDocument&, const QString& err) {
                    if (!ok)
                        qWarning() << "Yenileme komutu gönderilemedi:" << err;
                });
}
