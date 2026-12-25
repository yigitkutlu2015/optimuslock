#pragma once

#include <QObject>
#include <QString>

#include "supabase/SupabaseClient.h"

// Dosya paylaşımı: öğretmen yükler + komut gönderir, öğrenci indirir.
class FileShareService : public QObject {
    Q_OBJECT
public:
    static constexpr const char* kBucket = "optimuslock-shares";

    FileShareService(SupabaseClient* api, const QString& myDeviceId, QObject* parent = nullptr);

    void setMyDeviceId(const QString& id) { m_myId = id; }
    void setKurumKodu(const QString& kod) { m_kurumKodu = kod; }

    // targetDeviceId boş ise tüm bilgisayarlara gönderilir.
    void sendFile(const QString& filePath, const QString& targetDeviceId,
                  const SupabaseClient::Callback& cb);

    // Supabase Storage yolundaki dosyayı indirir.
    void download(const QString& storagePath, const QString& fileName);

signals:
    void fileReceived(const QString& localPath);
    void fileFailed(const QString& error);

private:
    SupabaseClient* m_api = nullptr;
    QString m_myId;
    QString m_kurumKodu;             // çok kiracılık (boşsa eklenmez)
};
