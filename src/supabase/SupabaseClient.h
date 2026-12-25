#pragma once

#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>

#include <functional>

// Supabase REST (PostgREST) ve Storage istemcisi.
class SupabaseClient : public QObject {
    Q_OBJECT
public:
    using Callback      = std::function<void(bool ok, const QJsonDocument& doc, const QString& error)>;
    using BytesCallback = std::function<void(bool ok, const QByteArray& data, const QString& error)>;

    SupabaseClient(const QString& baseUrl, const QString& anonKey, QObject* parent = nullptr);

    void get(const QString& restPath, const Callback& cb);
    void post(const QString& restPath, const QJsonDocument& body, const Callback& cb);
    void patch(const QString& restPath, const QJsonDocument& body, const Callback& cb);
    void del(const QString& restPath, const Callback& cb);

    // Storage: genel (public) bucket'e yükle / indir
    void uploadObject(const QString& bucket, const QString& objectPath,
                      const QByteArray& data, const QString& mimeType, const Callback& cb);
    void downloadObject(const QString& bucket, const QString& objectPath, const BytesCallback& cb);

    QString publicUrl(const QString& bucket, const QString& objectPath) const;
    QString baseUrl() const { return m_base; }
    QString anonKey() const { return m_key; }

    // Nesne yolundaki her segmenti yüzde kodlamasına çevirir.
    static QString encodeObjectPath(const QString& path);

private:
    QNetworkRequest makeRequest(const QString& path, bool withRepresentation) const;
    void dispatch(QNetworkReply* reply, const Callback& cb) const;
    void dispatchBytes(QNetworkReply* reply, const BytesCallback& cb) const;

    QNetworkAccessManager m_nam;
    QString m_base;   // sondaki / yok
    QString m_key;
};
