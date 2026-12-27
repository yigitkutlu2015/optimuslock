#pragma once

#include <QList>
#include <QString>
#include <QStringList>

// İşletim sistemine özgü işlemler (Windows / Pardus-Linux).
namespace Platform {

struct ProcessInfo {
    qint64 pid = 0;
    QString name;
};

QString computerName();
QString osDescription();
QString localIp();

QList<ProcessInfo> runningProcesses();
bool killProcess(qint64 pid, QString* error = nullptr);

// hosts dosyası üzerinden web sitesi engelleme
bool applyWebBlock(const QStringList& domains, QString* error = nullptr);
bool clearWebBlock(QString* error = nullptr);
void flushDns();

// Görev yöneticisi engeli (Windows: kayıt defteri; Linux: sinyal yok sayma)
bool setTaskGuard(bool enabled, QString* error = nullptr);

// Kilit ekranı sırasında klavye kısayollarını ve kapatmayı engelleme
void setKeyBlocking(bool enabled);
bool grabKeyboard(quintptr windowId, QString* error = nullptr);
void releaseKeyboard();
bool setPowerInhibit(bool enable, QString* error = nullptr);
void setLockdownPolicies(bool enable);

// Açılışta otomatik başlatma
bool setAutoStart(bool enable, QString* error = nullptr);

// Masaüstüne çalıştırma kısayolu oluştur
bool createDesktopShortcut(QString* error = nullptr);

// Güç işlemleri: kapat / yeniden başlat / oturumu kapat
bool shutdownComputer(QString* error = nullptr);
bool restartComputer(QString* error = nullptr);
bool logoffUser(QString* error = nullptr);

// Ses: ana ses seviyesini yüzde puanı kadar değiştir (-100..100),
// sesi kes / sesi aç
bool volumeStep(int deltaPercent, QString* error = nullptr);
bool setMute(bool mute, QString* error = nullptr);

} // namespace Platform
