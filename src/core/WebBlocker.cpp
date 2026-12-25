#include "WebBlocker.h"

#include "platform/Platform.h"
#include "supabase/Models.h"
#include "supabase/SupabaseClient.h"

#include <QDebug>
#include <QSettings>

namespace {
const char* kCacheKey = "appliedWebList";
} // namespace

WebBlocker::WebBlocker(SupabaseClient* api, QObject* parent)
    : QObject(parent)
    , m_api(api)
{
    m_timer.setInterval(30000);
    connect(&m_timer, &QTimer::timeout, this, [this]() { fetch(false); });
}

void WebBlocker::start()
{
    // Uygulama açılışında en son uygulanan listeyi hemen geri getir
    QSettings s(QStringLiteral("OptimusLock"), QStringLiteral("OptimusLock"));
    const QStringList cached = s.value(kCacheKey).toStringList();
    if (!cached.isEmpty())
        applyDomains(cached, true);
    m_timer.start();
    QTimer::singleShot(1500, this, [this]() { fetch(false); });
}

void WebBlocker::refreshNow()
{
    fetch(true);
}

void WebBlocker::fetch(bool force)
{
    if (m_busy || !m_api)
        return;
    m_busy = true;
    QString path =
        QStringLiteral("blocklist?kind=eq.web&enabled=eq.true&order=created_at.asc&limit=500");
    if (!m_kurumKodu.isEmpty())
        path += QStringLiteral("&kurum_kodu=eq.%1").arg(m_kurumKodu);
    m_api->get(path,
               [this, force](bool ok, const QJsonDocument& doc, const QString& err) {
                   m_busy = false;
                   if (!ok) {
                       qWarning() << "Web engel listesi alınamadı:" << err;
                       return;
                   }
                   const QList<BlockEntry> entries = BlockEntry::listFrom(doc);
                   QStringList domains;
                   domains.reserve(entries.size());
                   for (const BlockEntry& e : entries)
                       domains << e.value;
                   applyDomains(domains, force);
               });
}

void WebBlocker::applyDomains(const QStringList& domains, bool force)
{
    QStringList sorted = domains;
    sorted.removeDuplicates();
    sorted.sort();

    if (!force && sorted == m_lastTried)
        return; // değişiklik yok; tekrar deneme (yetki istemci döngüsü olmasın)
    m_lastTried = sorted;

    QString error;
    const bool ok = sorted.isEmpty() ? Platform::clearWebBlock(&error)
                                     : Platform::applyWebBlock(sorted, &error);
    if (!ok) {
        m_lastOk = false;
        qWarning() << "Web engeli uygulanamadı:" << error;
        emit appliedChanged(m_applied.size(), false);
        return;
    }

    m_lastOk = true;
    m_applied = sorted;
    QSettings s(QStringLiteral("OptimusLock"), QStringLiteral("OptimusLock"));
    s.setValue(kCacheKey, sorted);
    emit appliedChanged(m_applied.size(), true);
}
