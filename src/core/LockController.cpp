#include "LockController.h"

#include "core/TaskGuard.h"
#include "platform/Platform.h"
#include "ui/LockScreen.h"

#include <QDebug>

LockController::LockController(const QString& computerName, TaskGuard* taskGuard, QObject* parent)
    : QObject(parent)
    , m_computerName(computerName)
    , m_taskGuard(taskGuard)
{
}

void LockController::lock(const QString& message)
{
    if (m_locked) {
        if (m_screen)
            m_screen->reassert(message.isEmpty() ? QStringLiteral("Ekran kilitlendi.")
                                                 : message);
        return;
    }

    if (!m_screen)
        m_screen = new LockScreen(m_computerName);

    m_locked = true;
    m_screen->showLock(message.isEmpty() ? QStringLiteral("Ekran öğretmen komutuyla kilitlendi.")
                                         : message);

    // Kilit süresince kapatma/güç tuşları ve görev yöneticisi engellensin
    Platform::setPowerInhibit(true);
    Platform::setLockdownPolicies(true);
    Platform::setTaskGuard(true);

    qInfo() << "Ekran kilitlendi.";
    emit lockChanged(true);
}

void LockController::unlock()
{
    if (!m_locked)
        return;
    m_locked = false;

    if (m_screen)
        m_screen->hideLock();

    Platform::setPowerInhibit(false);
    Platform::setLockdownPolicies(false);

    // Kilit kalkınca görev yöneticisi koruması yapılandırmaya dönsün
    const bool wantGuard = m_taskGuard && m_taskGuard->isEnabled();
    Platform::setTaskGuard(wantGuard);

    qInfo() << "Ekran kilidi kaldırıldı.";
    emit lockChanged(false);
}
