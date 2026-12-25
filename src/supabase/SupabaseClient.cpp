#include "SupabaseClient.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QUrl>

SupabaseClient::SupabaseClient(const QString& baseUrl, const QString& anonKey, QObject* parent)
    : QObject(parent)
    , m_base(baseUrl)
    , m_key(anonKey.trimmed())
{
    while (m_base.endsWith(QLatin1Char('/')))
        m_base.chop(1);
    m_nam.setTransferTimeout(15000);
}

QNetworkRequest SupabaseClient::makeRequest(const QString& path, bool withRepresentation) const
{
    QNetworkRequest req{QUrl(m_base + QLatin1String("/rest/v1/") + path)};
    req.setRawHeader("apikey", m_key.toUtf8());
    req.setRawHeader("Authorization", QByteArray("Bearer ") + m_key.toUtf8());
    req.setRawHeader("Accept", "application/json");
    req.setRawHeader("Content-Type", "application/json");
    if (withRepresentation)
        req.setRawHeader("Prefer", "return=representation");
    return req;
}

void SupabaseClient::dispatch(QNetworkReply* reply, const Callback& cb) const
{
    connect(reply, &QNetworkReply::finished, this, [reply, cb]() {
        const QByteArray raw = reply->readAll();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonDocument doc = raw.isEmpty() ? QJsonDocument() : QJsonDocument::fromJson(raw);
        const QNetworkReply::NetworkError err = reply->error();
        reply->deleteLater();

        if (err != QNetworkReply::NoError) {
            QString msg;
            if (doc.isObject()) {
                const QJsonObject o = doc.object();
                msg = o.value(QLatin1String("message")).toString();
                if (msg.isEmpty())
                    msg = o.value(QLatin1String("error_description")).toString();
                if (msg.isEmpty())
                    msg = o.value(QLatin1String("error")).toString();
            }
            if (msg.isEmpty())
                msg = reply->errorString();
            if (status > 0)
                msg = QStringLiteral("HTTP %1: %2").arg(status).arg(msg);
            cb(false, doc, msg);
            return;
        }
        cb(true, doc, QString());
    });
}

void SupabaseClient::dispatchBytes(QNetworkReply* reply, const BytesCallback& cb) const
{
    connect(reply, &QNetworkReply::finished, this, [reply, cb]() {
        const QByteArray raw = reply->readAll();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QNetworkReply::NetworkError err = reply->error();
        const QString errText = reply->errorString();
        reply->deleteLater();

        if (err != QNetworkReply::NoError) {
            QString msg = errText;
            if (status > 0)
                msg = QStringLiteral("HTTP %1: %2").arg(status).arg(errText);
            const QJsonDocument doc = QJsonDocument::fromJson(raw);
            if (doc.isObject() && doc.object().contains(QLatin1String("message")))
                msg = doc.object().value(QLatin1String("message")).toString();
            cb(false, QByteArray(), msg);
            return;
        }
        cb(true, raw, QString());
    });
}

void SupabaseClient::get(const QString& restPath, const Callback& cb)
{
    auto* reply = m_nam.get(makeRequest(restPath, false));
    dispatch(reply, cb);
}

void SupabaseClient::post(const QString& restPath, const QJsonDocument& body, const Callback& cb)
{
    auto* reply = m_nam.post(makeRequest(restPath, true), body.toJson(QJsonDocument::Compact));
    dispatch(reply, cb);
}

void SupabaseClient::patch(const QString& restPath, const QJsonDocument& body, const Callback& cb)
{
    auto* reply = m_nam.sendCustomRequest(makeRequest(restPath, true), "PATCH",
                                          body.toJson(QJsonDocument::Compact));
    dispatch(reply, cb);
}

void SupabaseClient::del(const QString& restPath, const Callback& cb)
{
    auto* reply = m_nam.deleteResource(makeRequest(restPath, true));
    dispatch(reply, cb);
}

void SupabaseClient::uploadObject(const QString& bucket, const QString& objectPath,
                                  const QByteArray& data, const QString& mimeType,
                                  const Callback& cb)
{
    QNetworkRequest req{QUrl(m_base + QLatin1String("/storage/v1/object/") + bucket + QLatin1Char('/')
                             + objectPath)};
    req.setRawHeader("apikey", m_key.toUtf8());
    req.setRawHeader("Authorization", QByteArray("Bearer ") + m_key.toUtf8());
    req.setRawHeader("Content-Type", mimeType.toUtf8());
    req.setRawHeader("Prefer", "return=representation");
    auto* reply = m_nam.post(req, data);
    dispatch(reply, cb);
}

void SupabaseClient::downloadObject(const QString& bucket, const QString& objectPath,
                                    const BytesCallback& cb)
{
    QNetworkRequest req{QUrl(m_base + QLatin1String("/storage/v1/object/public/") + bucket
                             + QLatin1Char('/') + objectPath)};
    req.setRawHeader("apikey", m_key.toUtf8());
    req.setRawHeader("Authorization", QByteArray("Bearer ") + m_key.toUtf8());
    auto* reply = m_nam.get(req);
    dispatchBytes(reply, cb);
}

QString SupabaseClient::publicUrl(const QString& bucket, const QString& objectPath) const
{
    return m_base + QLatin1String("/storage/v1/object/public/") + bucket + QLatin1Char('/') + objectPath;
}

QString SupabaseClient::encodeObjectPath(const QString& path)
{
    const QStringList parts = path.split(QLatin1Char('/'));
    QStringList out;
    out.reserve(parts.size());
    for (const QString& p : parts)
        out.append(QString::fromLatin1(QUrl::toPercentEncoding(p)));
    return out.join(QLatin1Char('/'));
}
