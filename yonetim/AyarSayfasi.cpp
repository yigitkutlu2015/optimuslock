#include "AyarSayfasi.h"

#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPair>
#include <QPushButton>
#include <QSet>
#include <QTableWidget>
#include <QVBoxLayout>

#include <memory>

#include "Ortak.h"
#include "supabase/SupabaseClient.h"

AyarSayfasi::AyarSayfasi(AppConfig* cfg, SupabaseClient* sb, QWidget* parent)
    : QWidget(parent)
    , m_cfg(cfg)
    , m_sb(sb)
{
    auto* kolon = new QVBoxLayout(this);

    // ---- Bağlantı ----
    auto* bagGrup = new QGroupBox(QStringLiteral("Bağlantı"), this);
    auto* bagForm = new QFormLayout(bagGrup);
    m_url = new QLineEdit(m_cfg->url, bagGrup);
    m_key = new QLineEdit(m_cfg->key, bagGrup);
    m_kurum = new QLineEdit(m_cfg->kurumKodu, bagGrup);
    m_kurum->setPlaceholderText(QStringLiteral("Tek okul modu için boş bırakın"));
    bagForm->addRow(QStringLiteral("Supabase adresi"), m_url);
    bagForm->addRow(QStringLiteral("API anahtarı"), m_key);
    bagForm->addRow(QStringLiteral("Kurum kodu"), m_kurum);

    auto* bagAlt = new QHBoxLayout;
    auto* btnBagKaydet = new QPushButton(QStringLiteral("Bağlantıyı Kaydet"), bagGrup);
    auto* bagNot = new QLabel(
        QStringLiteral("Bağlantı değişiklikleri yeniden başlatmada uygulanır; "
                       "kurum kodu anında geçerli olur."),
        bagGrup);
    bagNot->setStyleSheet(QStringLiteral("color:#64748B; font-size:12px;"));
    bagAlt->addWidget(btnBagKaydet);
    bagAlt->addWidget(bagNot, 1);
    bagForm->addRow(QString(), bagAlt);
    kolon->addWidget(bagGrup);

    // ---- Ortak ayarlar ----
    auto* ayGrup = new QGroupBox(
        QStringLiteral("Ortak Ayarlar — Pano, Veli ve diğer programlar bu "
                       "anahtarları okur"),
        this);
    auto* ayKolon = new QVBoxLayout(ayGrup);
    m_tablo = new QTableWidget(ayGrup);
    m_tablo->setColumnCount(2);
    m_tablo->setHorizontalHeaderLabels({QStringLiteral("Anahtar"), QStringLiteral("Değer")});
    m_tablo->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tablo->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tablo->setAlternatingRowColors(true);
    ayKolon->addWidget(m_tablo, 1);

    auto* ayBtn = new QHBoxLayout;
    auto* btnSatir = new QPushButton(QStringLiteral("Yeni Satır"), ayGrup);
    auto* btnSil = new QPushButton(QStringLiteral("Seçileni Sil"), ayGrup);
    auto* btnOneri = new QPushButton(QStringLiteral("Önerilenleri Ekle"), ayGrup);
    auto* btnYenile = new QPushButton(QStringLiteral("Yenile"), ayGrup);
    auto* btnAyKaydet = new QPushButton(QStringLiteral("Ayarları Kaydet"), ayGrup);
    ayBtn->addWidget(btnSatir);
    ayBtn->addWidget(btnSil);
    ayBtn->addWidget(btnOneri);
    ayBtn->addStretch();
    ayBtn->addWidget(btnYenile);
    ayBtn->addWidget(btnAyKaydet);
    ayKolon->addLayout(ayBtn);
    kolon->addWidget(ayGrup, 1);

    m_durum = new QLabel(this);
    kolon->addWidget(m_durum);

    connect(btnBagKaydet, &QPushButton::clicked, this, &AyarSayfasi::baglantiKaydet);
    connect(btnAyKaydet, &QPushButton::clicked, this, &AyarSayfasi::ayarlariKaydet);
    connect(btnYenile, &QPushButton::clicked, this, &AyarSayfasi::yenile);
    connect(btnOneri, &QPushButton::clicked, this, &AyarSayfasi::onerileriEkle);
    connect(btnSatir, &QPushButton::clicked, this, [this] {
        const int r = m_tablo->rowCount();
        m_tablo->insertRow(r);
        m_tablo->setItem(r, 0, new QTableWidgetItem);
        m_tablo->setItem(r, 1, new QTableWidgetItem);
    });
    connect(btnSil, &QPushButton::clicked, this, [this] {
        const int r = m_tablo->currentRow();
        if (r >= 0)
            m_tablo->removeRow(r);
    });
}

void AyarSayfasi::yenile()
{
    m_url->setText(m_cfg->url);
    m_key->setText(m_cfg->key);
    m_kurum->setText(m_cfg->kurumKodu);
    ayarlariYukle();
}

void AyarSayfasi::ayarlariYukle()
{
    m_tablo->setRowCount(0);
    ayarlariOku(m_sb, m_cfg->kurumKodu, [this](const QMap<QString, QString>& ayar) {
        m_tablo->setRowCount(ayar.size());
        int r = 0;
        for (auto it = ayar.constBegin(); it != ayar.constEnd(); ++it, ++r) {
            m_tablo->setItem(r, 0, new QTableWidgetItem(it.key()));
            m_tablo->setItem(r, 1, new QTableWidgetItem(it.value()));
        }
        m_durum->setText(m_cfg->kurumKodu.isEmpty()
                             ? QStringLiteral("Kurum kodu boş — ortak ayarlar için kurum "
                                              "kodu girin.")
                             : QStringLiteral("%1 ayar yüklendi.").arg(ayar.size()));
    });
}

void AyarSayfasi::baglantiKaydet()
{
    m_cfg->url = m_url->text().trimmed();
    m_cfg->key = m_key->text().trimmed();
    m_cfg->kurumKodu = m_kurum->text().trimmed();
    m_cfg->save();
    emit kaydedildi();
    m_durum->setText(
        QStringLiteral("Kaydedildi — bağlantı yeniden başlatmada, kurum kodu anında "
                       "geçerli olur."));
    ayarlariYukle();
}

void AyarSayfasi::ayarlariKaydet()
{
    if (m_cfg->kurumKodu.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Ayarlar"),
                             QStringLiteral("Ortak ayarlar için önce kurum kodu girin."));
        return;
    }
    // Satırları topla
    QVector<QPair<QString, QString>> satirlar;
    for (int r = 0; r < m_tablo->rowCount(); ++r) {
        const auto* a = m_tablo->item(r, 0);
        const auto* d = m_tablo->item(r, 1);
        const QString anahtar = a ? a->text().trimmed() : QString();
        if (anahtar.isEmpty())
            continue;
        satirlar.append({anahtar, d ? d->text() : QString()});
    }
    if (satirlar.isEmpty()) {
        m_durum->setText(QStringLiteral("Kaydedilecek satır yok."));
        return;
    }

    m_durum->setText(QStringLiteral("Kaydediliyor…"));
    auto kalan = std::make_shared<int>(satirlar.size());
    auto hata = std::make_shared<QString>();
    for (const auto& s : satirlar) {
        ayarYaz(m_sb, m_cfg->kurumKodu, s.first, s.second,
                [this, kalan, hata](bool ok, const QString& err) {
                    if (!ok && hata->isEmpty())
                        *hata = err;
                    if (--(*kalan) == 0) {
                        m_durum->setText(hata->isEmpty()
                                             ? QStringLiteral("Ayarlar kaydedildi.")
                                             : QStringLiteral("Bazı ayarlar yazılamadı: %1")
                                                   .arg(*hata));
                    }
                });
    }
}

void AyarSayfasi::onerileriEkle()
{
    struct Oneri {
        const char* anahtar;
        const char* deger;
    };
    static const Oneri oneriler[] = {
        {"pano.okul_adi", "OptimusLock Okulu"},
        {"nobet.yer", "Giriş"},
        {"nobet.gunluk", "2"},
    };
    QSet<QString> mevcut;
    for (int r = 0; r < m_tablo->rowCount(); ++r)
        if (const auto* i = m_tablo->item(r, 0))
            mevcut.insert(i->text().trimmed());
    for (const auto& o : oneriler) {
        if (mevcut.contains(QString::fromLatin1(o.anahtar)))
            continue;
        const int r = m_tablo->rowCount();
        m_tablo->insertRow(r);
        m_tablo->setItem(r, 0, new QTableWidgetItem(QString::fromLatin1(o.anahtar)));
        m_tablo->setItem(r, 1, new QTableWidgetItem(QString::fromLatin1(o.deger)));
    }
    m_durum->setText(QStringLiteral("Önerilen anahtarlar eklendi — \"Ayarları "
                                   "Kaydet\" ile onaylayın."));
}
