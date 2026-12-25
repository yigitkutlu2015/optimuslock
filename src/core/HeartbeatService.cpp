#include "HeartbeatService.h"

#include "platform/Platform.h"
#include "supabase/Models.h"
#include "supabase/SupabaseClient.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>

HeartbeatService::HeartbeatService(SupabaseClient* api, AppConfig* cfg, QObject* parent)
    : QObject(parent)
    , m_api(api)
    , m_cfg(cfg)
{
    m_timer.setInterval(10000);
    connect(&m_timer, &QTimer::timeout, this, &HeartbeatService::tick);
}

void HeartbeatService::setExtraFieldsProvider(std::function<QJsonObject()> provider)
{
    m_extra = std::move(provider);
}

void HeartbeatService::start()
{
    m_timer.start();
    QTimer::singleShot(0, this, &HeartbeatService::tick);
}

void HeartbeatService::stop()
{
    m_timer.stop();
}

QJsonObject HeartbeatService::baseFields() const
{
    QJsonObject o;
    o.insert(QStringLiteral("last_seen"), QStringLiteral("now"));
    o.insert(QStringLiteral("ip"), Platform::localIp());
    o.insert(QStringLiteral("os"), Platform::osDescription());
    o.insert(QStringLiteral("app_version"), QCoreApplication::applicationVersion());
    if (m_extra)
    {
        const QJsonObject extra = m_extra();
        for (auto it = extra.constBegin(); it != extra.constEnd(); ++it)
            o.insert(it.key(), it.value());
    }
    return o;
}

void HeartbeatService::tick()
{
    if (m_busy || !m_cfg)
        return;
    m_busy = true;

    if (m_cfg->deviceId.isEmpty()) {
        // Kayıt yok -> oluştur
        QJsonObject body = baseFields();
        body.insert(QStringLiteral("name"), m_cfg->computerName);
        body.insert(QStringLiteral("role"), m_cfg->role);
        if (!m_cfg->kurumKodu.isEmpty())
            body.insert(QStringLiteral("kurum_kodu"), m_cfg->kurumKodu);
        m_api->post(QStringLiteral("devices"), QJsonDocument(body),
                    [this](bool ok, const QJsonDocument& doc, const QString& err) {
                        m_busy = false;
                        if (!ok) {
                            emit heartbeatFailed(err);
                            return;
                        }
                        const QJsonArray arr = doc.array();
                        if (arr.isEmpty()) {
                            emit heartbeatFailed(QStringLiteral("Cihaz kaydı oluşturulamadı."));
                            return;
                        }
                        const QString id = arr.at(0).toObject().value(QLatin1String("id")).toString();
                        m_cfg->deviceId = id;
                        m_cfg->save();
                        emit heartbeatOk();
                        emit deviceRegistered(id);
                    });
        return;
    }

    const QJsonObject body = baseFields();
    const QString path = QStringLiteral("devices?id=eq.%1").arg(m_cfg->deviceId);
    m_api->patch(path, QJsonDocument(body),
                 [this](bool ok, const QJsonDocument& doc, const QString& err) {
                     m_busy = false;
                     if (!ok) {
                         emit heartbeatFailed(err);
                         return;
                     }
                     if (doc.isArray() && doc.array().isEmpty()) {
                         // Cihaz kaydı silinmiş -> yeniden oluştur
                         m_cfg->deviceId.clear();
                         m_cfg->save();
                         QTimer::singleShot(0, this, &HeartbeatService::tick);
                     } else {
                         emit heartbeatOk();
                     }
                 });
}
