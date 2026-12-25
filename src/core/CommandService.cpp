#include "CommandService.h"

#include "supabase/SupabaseClient.h"

#include <QDebug>
#include <QJsonDocument>
#include <QJsonObject>

CommandService::CommandService(SupabaseClient* api, DeviceIdProvider deviceId, Executor executor,
                               QObject* parent)
    : QObject(parent)
    , m_api(api)
    , m_deviceId(std::move(deviceId))
    , m_executor(std::move(executor))
{
    connect(&m_timer, &QTimer::timeout, this, &CommandService::poll);
}

void CommandService::start(int intervalMs)
{
    m_timer.start(intervalMs);
    QTimer::singleShot(500, this, &CommandService::pollNow);
}

void CommandService::pollNow()
{
    poll();
}

void CommandService::poll()
{
    if (m_busy || !m_api)
        return;
    const QString id = m_deviceId ? m_deviceId() : QString();
    if (id.isEmpty())
        return; // cihaz henüz kaydedilmedi

    m_busy = true;
    QString path;
    if (m_kurumKodu.isEmpty()) {
        path = QStringLiteral(
            "commands?status=eq.pending&or=(device_id.eq.%1,device_id.is.null)"
            "&order=created_at.asc&limit=20")
                   .arg(id);
    } else {
        // Kendi cihazım + aynı kuruma ait broadcast komutları
        path = QStringLiteral(
            "commands?status=eq.pending&or=(device_id.eq.%1,"
            "and(device_id.is.null,kurum_kodu.eq.%2))"
            "&order=created_at.asc&limit=20")
                   .arg(id, m_kurumKodu);
    }

    m_api->get(path, [this](bool ok, const QJsonDocument& doc, const QString& err) {
        m_busy = false;
        if (!ok) {
            qWarning() << "Komut listesi alınamadı:" << err;
            return;
        }
        const QList<Command> commands = Command::listFrom(doc);
        for (const Command& c : commands) {
            QString resultError;
            if (m_executor)
                resultError = m_executor(c);

            QJsonObject upd;
            upd.insert(QStringLiteral("status"),
                       resultError.isEmpty() ? QStringLiteral("done") : QStringLiteral("failed"));
            upd.insert(QStringLiteral("completed_at"), QStringLiteral("now"));
            if (!resultError.isEmpty())
                upd.insert(QStringLiteral("error"), resultError);

            m_api->patch(QStringLiteral("commands?id=eq.%1").arg(c.id), QJsonDocument(upd),
                         [](bool updateOk, const QJsonDocument&, const QString& updateErr) {
                             if (!updateOk)
                                 qWarning() << "Komut durumu güncellenemedi:" << updateErr;
                         });
        }
    });
}
