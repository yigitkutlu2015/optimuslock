#include "AppBlocker.h"

#include "platform/Platform.h"
#include "supabase/Models.h"
#include "supabase/SupabaseClient.h"

#include <QCoreApplication>
#include <QDebug>

AppBlocker::AppBlocker(SupabaseClient* api, TaskGuardProvider taskGuardEnabled, QObject* parent)
    : QObject(parent)
    , m_api(api)
    , m_taskGuard(std::move(taskGuardEnabled))
{
    m_scanTimer.setInterval(5000);
    connect(&m_scanTimer, &QTimer::timeout, this, &AppBlocker::scan);
    m_fetchTimer.setInterval(60000);
    connect(&m_fetchTimer, &QTimer::timeout, this, [this]() { fetchList(); });
}

void AppBlocker::start()
{
    fetchList();
    m_scanTimer.start();
    m_fetchTimer.start();
    QTimer::singleShot(2000, this, &AppBlocker::scan);
}

void AppBlocker::refreshNow()
{
    fetchList();
}

void AppBlocker::fetchList()
{
    if (m_busy || !m_api)
        return;
    m_busy = true;
    QString path =
        QStringLiteral("blocklist?kind=eq.app&enabled=eq.true&order=created_at.asc&limit=500");
    if (!m_kurumKodu.isEmpty())
        path += QStringLiteral("&kurum_kodu=eq.%1").arg(m_kurumKodu);
    m_api->get(path,
               [this](bool ok, const QJsonDocument& doc, const QString& err) {
                   m_busy = false;
                   if (!ok) {
                       qWarning() << "Uygulama engel listesi alınamadı:" << err;
                       return;
                   }
                   const QList<BlockEntry> entries = BlockEntry::listFrom(doc);
                   QStringList names;
                   names.reserve(entries.size());
                   for (const BlockEntry& e : entries)
                       names << e.value;
                   setNames(names);
                   emit listChanged(names.size());
               });
}

void AppBlocker::setNames(const QStringList& list)
{
    m_names.clear();
    for (QString s : list) {
        s = s.trimmed().toLower();
        if (s.isEmpty())
            continue;
        m_names.insert(s);
        if (s.endsWith(QLatin1String(".exe")))
            m_names.insert(s.chopped(4));
        else
            m_names.insert(s + QStringLiteral(".exe"));
    }
}

void AppBlocker::scan()
{
    const bool guard = m_taskGuard ? m_taskGuard() : false;

    // Görev yöneticisi benzeri araçlar (koruma açıkken)
    static const QStringList kTaskManagers = [] {
#ifdef Q_OS_WIN
        return QStringList{QStringLiteral("taskmgr.exe")};
#else
        return QStringList{
            QStringLiteral("gnome-system-monitor"), QStringLiteral("ksysguard"),
            QStringLiteral("xfce4-taskmanager"),    QStringLiteral("lxtask"),
            QStringLiteral("mate-system-monitor"),  QStringLiteral("plasma-systemmonitor"),
            QStringLiteral("lxqt-taskmanager"),
        };
#endif
    }();

    const qint64 myPid = QCoreApplication::applicationPid();
    const auto procs = Platform::runningProcesses();
    for (const Platform::ProcessInfo& p : procs) {
        if (p.pid == myPid || p.pid <= 0)
            continue;
        const QString n = p.name.toLower();
        bool match = m_names.contains(n);
        if (!match && guard && kTaskManagers.contains(n))
            match = true;
        if (match) {
            QString err;
            if (Platform::killProcess(p.pid, &err)) {
                ++m_killed;
                emit processBlocked(p.name);
                qInfo() << "Engellenen süreç:" << p.name << "(" << p.pid << ")";
            } else {
                qWarning() << "Süreç durdurulamadı:" << err;
            }
        }
    }
}
