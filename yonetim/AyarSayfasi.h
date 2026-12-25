#pragma once

#include <QWidget>

#include "AppConfig.h"

class SupabaseClient;
class QTableWidget;
class QLineEdit;
class QLabel;

/// Ayarlar sayfası: Supabase bağlantı bilgileri + bütün OptimusLock
/// programlarını (Pano, Veli, Öğrenci…) yöneten ortak anahtar-değer
/// ayarları (`ayarlar` tablosu).
class AyarSayfasi : public QWidget {
    Q_OBJECT
public:
    AyarSayfasi(AppConfig* cfg, SupabaseClient* sb, QWidget* parent = nullptr);

    void yenile();

signals:
    void kaydedildi();

private:
    void ayarlariYukle();
    void baglantiKaydet();
    void ayarlariKaydet();
    void onerileriEkle();

    AppConfig* m_cfg;
    SupabaseClient* m_sb;
    QLineEdit* m_url;
    QLineEdit* m_key;
    QLineEdit* m_kurum;
    QTableWidget* m_tablo;
    QLabel* m_durum;
};
