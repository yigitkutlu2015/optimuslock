#pragma once

#include <QJsonObject>
#include <QVector>
#include <QWidget>

#include "AppConfig.h"

class SupabaseClient;
class QLabel;
class QTimer;
class QVBoxLayout;

/// Dijital Pano: tam ekran, çerçevesiz gösterge.
/// Saat/tarih, içinde bulunulan ve sıradaki ders, duyuru karuseli
/// ve günün yoklama özeti — 30 sn'de bir Supabase'den tazelenir.
class PanoWindow : public QWidget {
    Q_OBJECT
public:
    explicit PanoWindow(QWidget* parent = nullptr);

protected:
    void keyPressEvent(QKeyEvent* ev) override;

private:
    void ilkAyarKur();                       // ilk açılışta kurum kodu sor
    void yenile();                           // üç sorguyu paralel başlat
    void dersleriYukle();                    // ders_programi → m_dersler
    void duyurulariYukle();                  // pano_duyuru → m_duyurular
    void yoklamayiYukle();                   // yoklama özeti → m_yoklama*
    void karuselAdimla();                    // sıradaki duyuruya geç
    void saatGuncelle();                     // saat + tarih + ders vurgusu

    QString dersMetni(const QJsonObject& d) const;   // "08:30-09:20 Matematik"
    int aktifDersIndex() const;                      // şu anki ders (yoksa -1)

    AppConfig m_cfg;
    SupabaseClient* m_sb = nullptr;

    // Üst: saat + tarih
    QLabel* m_saat = nullptr;
    QLabel* m_tarih = nullptr;
    QLabel* m_okul = nullptr;

    // Orta: dersler
    QLabel* m_aktifDers = nullptr;
    QLabel* m_sonrakiDers = nullptr;

    // Duyuru karuseli
    QLabel* m_duyuruTip = nullptr;
    QLabel* m_duyuruBaslik = nullptr;
    QLabel* m_duyuruIcerik = nullptr;
    int m_karuselIndex = -1;

    // Alt: yoklama özeti
    QLabel* m_yoklama = nullptr;
    QLabel* m_durum = nullptr;              // bağlantı hatası vb.

    QTimer* m_saatZaman = nullptr;          // 1 sn
    QTimer* m_karuselZaman = nullptr;       // 10 sn
    QTimer* m_tazeZaman = nullptr;          // 30 sn

    struct Ders {
        int gun = 0;
        QString baslangic;   // "HH:MM:SS"
        QString bitis;
        QString ad;
        QString ogretmen;
        QString sinif;
    };
    QVector<Ders> m_dersler;

    struct Duyuru {
        QString id;
        QString baslik;
        QString icerik;
        QString tip;
        QString baslangic;   // "YYYY-MM-DD" | ""
        QString bitis;
        int sira = 0;
    };
    QVector<Duyuru> m_duyurular;

    int m_var = -1;   // -1 = henüz yüklendi
    int m_yok = -1;
    int m_toplam = -1;
};
