#pragma once

#include <QObject>
#include <QString>

class LockScreen;
class TaskGuard;

// Ekran kilidini yönetir: kilit ekranını gösterir, klavye/kapatma engellerini kurar.
class LockController : public QObject {
    Q_OBJECT
public:
    LockController(const QString& computerName, TaskGuard* taskGuard, QObject* parent = nullptr);

    bool isLocked() const { return m_locked; }

public slots:
    void lock(const QString& message);
    void unlock();

signals:
    void lockChanged(bool locked);

private:
    QString m_computerName;
    TaskGuard* m_taskGuard = nullptr;
    LockScreen* m_screen = nullptr;
    bool m_locked = false;
};
