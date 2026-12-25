#include "YonetimWindow.h"

#include <QLabel>
#include <QStatusBar>
#include <QTabWidget>

#include "AyarSayfasi.h"
#include "NobetSayfasi.h"
#include "OgrenciSayfasi.h"
#include "PanoSayfasi.h"
#include "supabase/SupabaseClient.h"

YonetimWindow::YonetimWindow(QWidget* parent)
    : QMainWindow(parent)
{
    m_cfg = AppConfig::load();
    m_sb = new SupabaseClient(m_cfg.url, m_cfg.key, this);

    setWindowTitle(QStringLiteral("OptimusLock Yönetim"));
    resize(1120, 740);

    m_sekmeler = new QTabWidget(this);
    m_ogrenci = new OgrenciSayfasi(&m_cfg, m_sb, this);
    m_nobet = new NobetSayfasi(&m_cfg, m_sb, this);
    m_pano = new PanoSayfasi(&m_cfg, m_sb, this);
    m_ayar = new AyarSayfasi(&m_cfg, m_sb, this);

    m_sekmeler->addTab(m_ogrenci, QStringLiteral("Öğrenciler"));
    m_sekmeler->addTab(m_nobet, QStringLiteral("Nöbet"));
    m_sekmeler->addTab(m_pano, QStringLiteral("Pano Duyuruları"));
    m_sekmeler->addTab(m_ayar, QStringLiteral("Ayarlar"));
    setCentralWidget(m_sekmeler);

    // Sekme değişince o sayfayı tazele
    connect(m_sekmeler, &QTabWidget::currentChanged, this, [this](int i) {
        if (auto* s = qobject_cast<QWidget*>(m_sekmeler->widget(i))) {
            if (s == m_ogrenci)
                m_ogrenci->yenile();
            else if (s == m_nobet)
                m_nobet->yenile();
            else if (s == m_pano)
                m_pano->yenile();
            else if (s == m_ayar)
                m_ayar->yenile();
        }
    });

    m_durum = new QLabel(this);
    statusBar()->addPermanentWidget(m_durum, 1);
    const auto guncelleDurum = [this]() {
        const QString kurum = m_cfg.kurumKodu.isEmpty()
                                  ? QStringLiteral("(tek okul)")
                                  : m_cfg.kurumKodu;
        m_durum->setText(QStringLiteral("Kurum: %1   ·   %2").arg(kurum, m_cfg.url));
    };
    guncelleDurum();
    connect(m_ayar, &AyarSayfasi::kaydedildi, this, guncelleDurum);

    m_ogrenci->yenile();
}
