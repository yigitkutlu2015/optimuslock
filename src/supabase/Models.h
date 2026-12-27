#pragma once

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QRegularExpression>
#include <QString>

// Supabase/PostgREST tarih alanlarını çözümle (fraksiyonel saniyeyi ms'e kırp).
inline QDateTime olParseIso(const QString& iso)
{
    if (iso.isEmpty())
        return {};
    QString t = iso;
    const int dot = t.indexOf(QLatin1Char('.'));
    if (dot > 0) {
        int end = dot + 1;
        while (end < t.size() && t.at(end).isDigit())
            ++end;
        if (end - dot - 1 > 3)
            t = t.left(dot + 4) + t.mid(end);
    }
    // Saat dilimi belirtilmemişse UTC kabul et
    static const QRegularExpression tzRe(QStringLiteral("(Z|[+-]\\d{2}:?\\d{2})$"));
    if (!tzRe.match(t).hasMatch())
        t += QLatin1Char('Z');
    return QDateTime::fromString(t, Qt::ISODate);
}

struct Device {
    QString id;
    QString name;
    QString role;        // student | teacher
    QString os;
    QString appVersion;
    QString ip;
    QDateTime lastSeen;
    QDateTime createdAt;
    bool taskGuard = false;
    bool locked = false;
    int webBlockCount = 0;
    int appBlockCount = 0;

    static Device fromJson(const QJsonObject& o)
    {
        Device d;
        d.id           = o.value(QLatin1String("id")).toString();
        d.name         = o.value(QLatin1String("name")).toString();
        d.role         = o.value(QLatin1String("role")).toString();
        d.os           = o.value(QLatin1String("os")).toString();
        d.appVersion   = o.value(QLatin1String("app_version")).toString();
        d.ip           = o.value(QLatin1String("ip")).toString();
        d.lastSeen     = olParseIso(o.value(QLatin1String("last_seen")).toString());
        d.createdAt    = olParseIso(o.value(QLatin1String("created_at")).toString());
        d.taskGuard    = o.value(QLatin1String("task_guard")).toBool();
        d.locked       = o.value(QLatin1String("locked")).toBool();
        d.webBlockCount = o.value(QLatin1String("web_block_count")).toInt();
        d.appBlockCount = o.value(QLatin1String("app_block_count")).toInt();
        return d;
    }

    static QList<Device> listFrom(const QJsonDocument& doc)
    {
        QList<Device> out;
        if (!doc.isArray())
            return out;
        const QJsonArray arr = doc.array();
        out.reserve(arr.size());
        for (const QJsonValue& v : arr)
            out.append(fromJson(v.toObject()));
        return out;
    }

    bool isOnline(int timeoutSec = 35) const
    {
        if (!lastSeen.isValid())
            return false;
        return qAbs(lastSeen.msecsTo(QDateTime::currentDateTimeUtc())) < qint64(timeoutSec) * 1000;
    }

    QString roleTr() const
    {
        return role == QLatin1String("teacher") ? QStringLiteral("Öğretmen") : QStringLiteral("Öğrenci");
    }
};

struct Command {
    QString id;
    QString deviceId;   // boş = tüm bilgisayarlara (broadcast)
    QString type;
    QString status;     // pending | done | failed
    QString error;
    QJsonObject payload;
    QDateTime createdAt;
    QDateTime completedAt;

    static Command fromJson(const QJsonObject& o)
    {
        Command c;
        c.id          = o.value(QLatin1String("id")).toString();
        c.deviceId    = o.value(QLatin1String("device_id")).toString();
        c.type        = o.value(QLatin1String("type")).toString();
        c.status      = o.value(QLatin1String("status")).toString();
        c.error       = o.value(QLatin1String("error")).toString();
        c.payload     = o.value(QLatin1String("payload")).toObject();
        c.createdAt   = olParseIso(o.value(QLatin1String("created_at")).toString());
        c.completedAt = olParseIso(o.value(QLatin1String("completed_at")).toString());
        return c;
    }

    static QList<Command> listFrom(const QJsonDocument& doc)
    {
        QList<Command> out;
        if (!doc.isArray())
            return out;
        const QJsonArray arr = doc.array();
        out.reserve(arr.size());
        for (const QJsonValue& v : arr)
            out.append(fromJson(v.toObject()));
        return out;
    }

    QString typeTr() const
    {
        if (type == QLatin1String("lock")) return QStringLiteral("Ekran kilitle");
        if (type == QLatin1String("unlock")) return QStringLiteral("Kilidi kaldır");
        if (type == QLatin1String("taskguard")) return QStringLiteral("Görev yöneticisi koruması");
        if (type == QLatin1String("reload")) return QStringLiteral("Engel listesini yenile");
        if (type == QLatin1String("send_file")) return QStringLiteral("Dosya gönder");
        if (type == QLatin1String("message")) return QStringLiteral("Mesaj");
        if (type == QLatin1String("shutdown")) return QStringLiteral("Bilgisayarı kapat");
        if (type == QLatin1String("restart")) return QStringLiteral("Yeniden başlat");
        if (type == QLatin1String("logoff")) return QStringLiteral("Oturumu kapat");
        if (type == QLatin1String("volume_up")) return QStringLiteral("Sesi aç");
        if (type == QLatin1String("volume_down")) return QStringLiteral("Sesi kıs");
        if (type == QLatin1String("mute")) return QStringLiteral("Sesi kes / aç");
        if (type == QLatin1String("screenshot")) return QStringLiteral("Ekran görüntüsü al");
        if (type == QLatin1String("open_path")) return QStringLiteral("Yol / adres aç");
        if (type == QLatin1String("kill_task")) return QStringLiteral("Görevi sonlandır");
        if (type == QLatin1String("autostart")) return QStringLiteral("Otomatik başlatma");
        if (type == QLatin1String("desktop_shortcut")) return QStringLiteral("Masaüstü kısayolu");
        if (type == QLatin1String("screen_share")) return QStringLiteral("Ekranı paylaş");
        return type;
    }

    QString statusTr() const
    {
        if (status == QLatin1String("done")) return QStringLiteral("Tamamlandı");
        if (status == QLatin1String("failed")) return QStringLiteral("Başarısız");
        return QStringLiteral("Bekliyor");
    }
};

struct BlockEntry {
    QString id;
    QString kind;   // web | app
    QString value;
    bool enabled = true;
    QDateTime createdAt;

    static BlockEntry fromJson(const QJsonObject& o)
    {
        BlockEntry b;
        b.id        = o.value(QLatin1String("id")).toString();
        b.kind      = o.value(QLatin1String("kind")).toString();
        b.value     = o.value(QLatin1String("value")).toString();
        b.enabled   = o.value(QLatin1String("enabled")).toBool();
        b.createdAt = olParseIso(o.value(QLatin1String("created_at")).toString());
        return b;
    }

    static QList<BlockEntry> listFrom(const QJsonDocument& doc)
    {
        QList<BlockEntry> out;
        if (!doc.isArray())
            return out;
        const QJsonArray arr = doc.array();
        out.reserve(arr.size());
        for (const QJsonValue& v : arr)
            out.append(fromJson(v.toObject()));
        return out;
    }
};
