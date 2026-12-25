#include "TaskGuard.h"

#include "app/AppConfig.h"
#include "platform/Platform.h"

#include <QDebug>

TaskGuard::TaskGuard(AppConfig* cfg, QObject* parent)
    : QObject(parent)
    , m_cfg(cfg)
{
}

bool TaskGuard::isEnabled() const
{
    return m_cfg && m_cfg->taskGuard;
}

void TaskGuard::setEnabled(bool on)
{
    if (!m_cfg || m_cfg->taskGuard == on)
        return;

    QString error;
    if (!Platform::setTaskGuard(on, &error)) {
        qWarning() << "Görev yöneticisi koruması ayarlanamadı:" << error;
        return; // durumu değiştirme
    }
    m_cfg->taskGuard = on;
    m_cfg->save();
    qInfo() << "Görev yöneticisi koruması:" << (on ? "açık" : "kapalı");
    emit changed(on);
}
