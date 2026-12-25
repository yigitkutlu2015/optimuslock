#pragma once

#include <QVector>
#include <QWidget>

#include "AppConfig.h"

class SupabaseClient;
class QTableWidget;
class QLabel;

/// Pano duyuru sayfası: dijital panoda gösterilecek duyuruların
/// yazımı (başlık, içerik, tip, tarih aralığı, sıralama).
class PanoSayfasi : public QWidget {
    Q_OBJECT
public:
    PanoSayfasi(AppConfig* cfg, SupabaseClient* sb, QWidget* parent = nullptr);

    void yenile();

private:
    struct Duyuru {
        QString id;
        QString baslik;
        QString icerik;
        QString tip;
        QString baslangic; // 'YYYY-MM-DD' | boş
        QString bitis;
        bool aktif = true;
        int sira = 0;
    };

    void yukle();
    bool secili(Duyuru& out) const;
    void dialogAc(const Duyuru* mevcut);
    void sil();

    AppConfig* m_cfg;
    SupabaseClient* m_sb;
    QTableWidget* m_tablo;
    QLabel* m_durum;
    QVector<Duyuru> m_liste;
};
