#pragma once

#include <QVector>
#include <QWidget>

#include "AppConfig.h"

class SupabaseClient;
class QTableWidget;
class QLabel;

/// Öğrenci yönetimi sayfası: listeleme, ekleme/düzenleme/silme,
/// veli kodu üretme ve e-Okul sınıf listesinden toplu aktarım.
class OgrenciSayfasi : public QWidget {
    Q_OBJECT
public:
    OgrenciSayfasi(AppConfig* cfg, SupabaseClient* sb, QWidget* parent = nullptr);

    void yenile();

private:
    struct Ogrenci {
        QString id;
        QString no;       // ogrenci_no
        QString tc;       // tc_no
        QString ad;
        QString sinif;
        QString veliAdi;
        QString veliTel;
        QString veliKod;
        QString pinHash;  // veli_pin_hash
    };

    void yukle();
    bool secili(Ogrenci& out) const;
    void dialogAc(const Ogrenci* mevcut); // nullptr = yeni kayıt
    void sil();
    void kodUret();
    void eOkulAktar();

    AppConfig* m_cfg;
    SupabaseClient* m_sb;
    QTableWidget* m_tablo;
    QLabel* m_durum;
    QVector<Ogrenci> m_liste;
};
