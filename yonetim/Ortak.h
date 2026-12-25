#pragma once

// Yönetim programı için ortak yardımcılar (header-only).

#include <QCryptographicHash>
#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QRandomGenerator>
#include <QUrl>

#include <functional>

#include "supabase/SupabaseClient.h"

/// Metnin SHA-256 özetini (küçük harf onaltılık) üretir;
/// veli uygulamasındaki veli_pin_hash ile karşılaştırılır.
inline QString sha256Hex(const QString& text)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256).toHex());
}

/// Rastgele veli kodu üretir (8 haneli, büyük harf + rakam;
/// karıştırılması kolay I, O, 0, 1 karakterleri kullanılmaz).
inline QString veliKoduUret()
{
    static const QString harfler = QStringLiteral("ABCDEFGHJKLMNPQRSTUVWXYZ23456789");
    QString kod;
    kod.reserve(8);
    for (int i = 0; i < 8; ++i)
        kod.append(harfler.at(QRandomGenerator::global()->bounded(harfler.size())));
    return kod;
}

/// URL için yüzde kodlama.
inline QString urlKodla(const QString& s)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(s));
}

/// 'YYYY-MM-DD' biçiminde tarih metni.
inline QString tarihISO(const QDate& d)
{
    return d.toString(Qt::ISODate);
}

/// Ayar okuma yardımcısı: kurumun bütün ayarlarını çeker.
/// Kurum kodu boşsa boş harita döner (boş kurum ayarı yoktur).
inline void ayarlariOku(SupabaseClient* sb, const QString& kurum,
                         std::function<void(const QMap<QString, QString>&)> bitti)
{
    if (kurum.isEmpty()) {
        bitti({});
        return;
    }
    const QString yol =
        QStringLiteral("ayarlar?select=anahtar,deger&kurum_kodu=eq.") + urlKodla(kurum);
    sb->get(yol, [bitti](bool ok, const QJsonDocument& doc, const QString&) {
        QMap<QString, QString> sonuc;
        if (ok && doc.isArray()) {
            const auto arr = doc.array();
            for (const auto& v : arr) {
                const auto o = v.toObject();
                sonuc.insert(o.value(QLatin1String("anahtar")).toString(),
                             o.value(QLatin1String("deger")).toString());
            }
        }
        bitti(sonuc);
    });
}

/// Ayar yazma yardımcısı: varsa günceller, yoksa ekler (upsert).
inline void ayarYaz(SupabaseClient* sb, const QString& kurum, const QString& anahtar,
                     const QString& deger, std::function<void(bool, const QString&)> bitti = {})
{
    const QString ortak = QStringLiteral("kurum_kodu=eq.") + urlKodla(kurum);
    const QString son = QStringLiteral("&anahtar=eq.") + urlKodla(anahtar);
    sb->get(QStringLiteral("ayarlar?select=anahtar&") + ortak + son,
            [sb, ortak, son, kurum, anahtar, deger, bitti](bool ok, const QJsonDocument& doc,
                                                          const QString& err) {
                if (!ok) {
                    if (bitti)
                        bitti(false, err);
                    return;
                }
                QJsonObject satir;
                satir.insert(QLatin1String("kurum_kodu"), kurum);
                satir.insert(QLatin1String("anahtar"), anahtar);
                satir.insert(QLatin1String("deger"), deger);
                const bool varMi = doc.isArray() && !doc.array().isEmpty();
                if (varMi) {
                    sb->patch(QStringLiteral("ayarlar?") + ortak + son, QJsonDocument(satir),
                             [bitti](bool ok2, const QJsonDocument&, const QString& e2) {
                                 if (bitti)
                                     bitti(ok2, e2);
                             });
                } else {
                    sb->post(QStringLiteral("ayarlar"), QJsonDocument(satir),
                             [bitti](bool ok2, const QJsonDocument&, const QString& e2) {
                                 if (bitti)
                                     bitti(ok2, e2);
                             });
                }
            });
}
