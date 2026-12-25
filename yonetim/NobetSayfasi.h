#pragma once

#include <QVector>
#include <QWidget>

#include "AppConfig.h"

class SupabaseClient;
class QTableWidget;
class QDateEdit;
class QLabel;

/// Nöbet sistemi sayfası: öğretmen listesi (sıralı) ve tarih bazlı
/// nöbet görevleri — otomatik dağıtım döngüsel (round-robin) yapılır.
class NobetSayfasi : public QWidget {
    Q_OBJECT
public:
    NobetSayfasi(AppConfig* cfg, SupabaseClient* sb, QWidget* parent = nullptr);

    void yenile();

private:
    struct Ogretmen {
        QString id;
        QString ad;
        QString brans;
        bool aktif = true;
        int sira = 0;
    };

    void ogretmenleriYukle();
    void gorevleriYukle();
    void ogretmenDialog(const Ogretmen* mevcut); // nullptr = yeni
    void ogretmenSil();
    void siraKaydir(bool yukari);
    void otomatikDagit();
    void gorevSil();
    void tarihiTemizle();

    AppConfig* m_cfg;
    SupabaseClient* m_sb;
    QTableWidget* m_ogretmenTablo;
    QTableWidget* m_gorevTablo;
    QDateEdit* m_tarih;
    QLabel* m_durum;
    QVector<Ogretmen> m_ogretmenler;
};
