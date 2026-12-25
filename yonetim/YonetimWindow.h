#pragma once

#include <QMainWindow>

#include "AppConfig.h"

class SupabaseClient;
class QTabWidget;
class QLabel;
class OgrenciSayfasi;
class NobetSayfasi;
class PanoSayfasi;
class AyarSayfasi;

/// Yönetim ana programı: bütün OptimusLock programlarının ayarlarını
/// yönetir — öğrenciler (e-Okul aktarımı), nöbet, pano duyuruları,
/// ortak ayarlar.
class YonetimWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit YonetimWindow(QWidget* parent = nullptr);

private:
    AppConfig m_cfg;
    SupabaseClient* m_sb = nullptr;
    QTabWidget* m_sekmeler = nullptr;
    QLabel* m_durum = nullptr;
    OgrenciSayfasi* m_ogrenci = nullptr;
    NobetSayfasi* m_nobet = nullptr;
    PanoSayfasi* m_pano = nullptr;
    AyarSayfasi* m_ayar = nullptr;
};
