#include "FileShareService.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeDatabase>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUuid>
#include <QDebug>

FileShareService::FileShareService(SupabaseClient* api, const QString& myDeviceId, QObject* parent)
    : QObject(parent)
    , m_api(api)
    , m_myId(myDeviceId)
{
}

void FileShareService::sendFile(const QString& filePath, const QString& targetDeviceId,
                                const SupabaseClient::Callback& cb)
{
    if (!m_api) {
        cb(false, QJsonDocument(), QStringLiteral("İstemci yok."));
        return;
    }
    const QFileInfo fi(filePath);
    if (!fi.exists() || !fi.isFile()) {
        cb(false, QJsonDocument(), QStringLiteral("Dosya bulunamadı: %1").arg(filePath));
        return;
    }
    if (fi.size() > qint64(200) * 1024 * 1024) {
        cb(false, QJsonDocument(), QStringLiteral("Dosya 200 MB sınırını aşıyor."));
        return;
    }

    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        cb(false, QJsonDocument(), QStringLiteral("Dosya okunamadı: %1").arg(filePath));
        return;
    }
    const QByteArray data = f.readAll();
    f.close();

    const QString date = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QString uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString objectPath = QStringLiteral("shares/%1-%2/%3").arg(date, uuid, fi.fileName());
    const QString encoded = SupabaseClient::encodeObjectPath(objectPath);
    const QString mime = QMimeDatabase().mimeTypeForFile(filePath).name();

    m_api->uploadObject(QString::fromLatin1(kBucket), encoded, data, mime,
                        [this, objectPath, fi, targetDeviceId, cb](bool ok, const QJsonDocument&,
                                                                   const QString& err) {
                            if (!ok) {
                                cb(false, QJsonDocument(),
                                   QStringLiteral("Yükleme başarısız: %1").arg(err));
                                return;
                            }

                            QJsonObject row;
                            row.insert(QStringLiteral("file_name"), fi.fileName());
                            row.insert(QStringLiteral("storage_path"), objectPath);
                            row.insert(QStringLiteral("size"), static_cast<double>(fi.size()));
                            if (!m_myId.isEmpty())
                                row.insert(QStringLiteral("sender"), m_myId);
                            if (!targetDeviceId.isEmpty())
                                row.insert(QStringLiteral("target_device"), targetDeviceId);
                            if (!m_kurumKodu.isEmpty())
                                row.insert(QStringLiteral("kurum_kodu"), m_kurumKodu);

                            m_api->post(QStringLiteral("share_files"), QJsonDocument(row),
                                        [this, objectPath, fi, targetDeviceId, cb](
                                            bool ok2, const QJsonDocument&, const QString& err2) {
                                            if (!ok2) {
                                                cb(false, QJsonDocument(),
                                                   QStringLiteral("Kayıt oluşturulamadı: %1")
                                                       .arg(err2));
                                                return;
                                            }

                                            QJsonObject payload;
                                            payload.insert(QStringLiteral("path"), objectPath);
                                            payload.insert(QStringLiteral("name"), fi.fileName());

                                            QJsonObject cmd;
                                            cmd.insert(QStringLiteral("type"),
                                                       QStringLiteral("send_file"));
                                            cmd.insert(QStringLiteral("payload"), payload);
                                            if (!targetDeviceId.isEmpty())
                                                cmd.insert(QStringLiteral("device_id"),
                                                           targetDeviceId);
                                            if (!m_myId.isEmpty())
                                                cmd.insert(QStringLiteral("created_by"), m_myId);
                                            if (!m_kurumKodu.isEmpty())
                                                cmd.insert(QStringLiteral("kurum_kodu"),
                                                           m_kurumKodu);

                                            m_api->post(QStringLiteral("commands"),
                                                        QJsonDocument(cmd), cb);
                                        });
                        });
}

void FileShareService::download(const QString& storagePath, const QString& fileName)
{
    if (!m_api || storagePath.isEmpty()) {
        emit fileFailed(QStringLiteral("İndirme için dosya yolu yok."));
        return;
    }
    const QString encoded = SupabaseClient::encodeObjectPath(storagePath);
    m_api->downloadObject(QString::fromLatin1(kBucket), encoded,
                          [this, storagePath, fileName](bool ok, const QByteArray& data,
                                                        const QString& err) {
                              if (!ok) {
                                  emit fileFailed(QStringLiteral("İndirme başarısız: %1").arg(err));
                                  return;
                              }

                              QString dirPath =
                                  QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
                              if (dirPath.isEmpty())
                                  dirPath = QDir::homePath();
                              dirPath += QStringLiteral("/OptimusLock");
                              QDir().mkpath(dirPath);

                              QString base = fileName;
                              if (base.isEmpty())
                                  base = QFileInfo(storagePath).fileName();
                              base = QFileInfo(base).fileName(); // dizin geçişini engelle
                              base.replace(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")),
                                           QStringLiteral("_"));
                              if (base.isEmpty())
                                  base = QStringLiteral("dosya.bin");

                              QString outPath = dirPath + QLatin1Char('/') + base;
                              int n = 1;
                              while (QFile::exists(outPath) && n < 1000) {
                                  const QFileInfo bi(base);
                                  const QString stem = bi.completeBaseName();
                                  const QString suffix = bi.suffix();
                                  outPath = dirPath + QLatin1Char('/') + stem
                                            + QStringLiteral("_%1").arg(n)
                                            + (suffix.isEmpty() ? QString()
                                                                : QLatin1Char('.') + suffix);
                                  ++n;
                              }

                              QFile out(outPath);
                              if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                                  emit fileFailed(
                                      QStringLiteral("Dosya yazılamadı: %1").arg(outPath));
                                  return;
                              }
                              out.write(data);
                              out.close();
                              qInfo() << "Dosya alındı:" << outPath;
                              emit fileReceived(outPath);
                          });
}
