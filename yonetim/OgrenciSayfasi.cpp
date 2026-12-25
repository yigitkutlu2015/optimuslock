#include "OgrenciSayfasi.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include "Ortak.h"
#include "supabase/SupabaseClient.h"

// ---------- e-Okul aktarım satırı ----------
namespace {
struct ESatir {
    QString no;
    QString tc;
    QString ad;
    QString sinif;
};

/// Yapıştırılan metni (e-Okul sınıf listesi) satırlara ayırır.
/// Ayırıcı: sekme (varsayılan), yoksa noktalı virgül, yoksa virgül.
/// İlk satır başlıksa sütunlar başlıktan eşleştirilir; değilse
/// e-Okul'un klasik sırası kabul edilir: Sıra No | TC | Ad | Soyad.
QVector<ESatir> eOkulAyristir(const QString& metin, const QString& varsayilanSinif,
                              QString* not_)
{
    QVector<ESatir> sonuc;
    QStringList satirlar = metin.split(QRegularExpression(QStringLiteral("[\\r\\n]+")),
                                       Qt::SkipEmptyParts);
    if (satirlar.isEmpty()) {
        if (not_)
            *not_ = QStringLiteral("Metin boş.");
        return sonuc;
    }

    // Ayırıcı seçimi (ilk satıra bakılır)
    const QString ilk = satirlar.first();
    QChar ayirici = QLatin1Char('\t');
    if (ilk.count(QLatin1Char('\t')) == 0) {
        if (ilk.count(QLatin1Char(';')) >= ilk.count(QLatin1Char(',')))
            ayirici = QLatin1Char(';');
        else
            ayirici = QLatin1Char(',');
    }

    auto hucreler = [&](const QString& s) {
        QStringList h = s.split(ayirici);
        for (QString& x : h)
            x = x.trimmed();
        return h;
    };

    // Başlık tespiti: "ad" ve ("soyad" | "sıra" | "tc") birlikte geçiyorsa
    const QStringList ilkHuc = hucreler(ilk);
    const QString birlesik = ilkHuc.join(QLatin1Char(' ')).toLower();
    const bool baslikVar = birlesik.contains(QLatin1String("ad"))
                           && (birlesik.contains(QLatin1String("soyad"))
                               || birlesik.contains(QLatin1String("sıra"))
                               || birlesik.contains(QLatin1String("sira"))
                               || birlesik.contains(QLatin1String("tc")));

    int iNo = 0, iTc = 1, iAd = 2, iSoyad = 3, iSinif = -1;
    int ilkSatir = 0;
    if (baslikVar) {
        ilkSatir = 1;
        iNo = iTc = iAd = iSoyad = iSinif = -1;
        for (int i = 0; i < ilkHuc.size(); ++i) {
            const QString h = ilkHuc.at(i).toLower();
            if (iNo < 0 && (h.contains(QLatin1String("sıra")) || h.contains(QLatin1String("sira"))
                            || h == QLatin1String("no")))
                iNo = i;
            else if (iTc < 0 && h.contains(QLatin1String("tc")))
                iTc = i;
            else if (iSoyad < 0 && h.contains(QLatin1String("soyad")))
                iSoyad = i;
            else if (iAd < 0
                     && (h.contains(QLatin1String("öğrenci ad")) || h.contains(QLatin1String("ogrenci ad"))
                         || h == QLatin1String("ad") || h == QLatin1String("adı")
                         || h == QLatin1String("adi")))
                iAd = i;
            else if (iSinif < 0
                     && (h.contains(QLatin1String("şube")) || h.contains(QLatin1String("sube"))
                         || h.contains(QLatin1String("sınıf")) || h.contains(QLatin1String("sinif"))))
                iSinif = i;
        }
        if (iAd < 0) {
            if (not_)
                *not_ = QStringLiteral("Başlıkta \"Ad\" sütunu bulunamadı.");
            return sonuc;
        }
    }

    int hatali = 0;
    for (int s = ilkSatir; s < satirlar.size(); ++s) {
        const QStringList h = hucreler(satirlar.at(s));
        auto al = [&](int i) { return (i >= 0 && i < h.size()) ? h.at(i) : QString(); };
        ESatir e;
        e.no = al(iNo);
        e.tc = al(iTc);
        e.ad = (al(iAd) + QLatin1Char(' ') + al(iSoyad)).simplified();
        e.sinif = al(iSinif);
        if (e.sinif.isEmpty())
            e.sinif = varsayilanSinif;
        if (e.ad.isEmpty() || e.ad == QLatin1String(" ")) {
            ++hatali;
            continue;
        }
        sonuc.append(e);
    }
    if (not_) {
        *not_ = QStringLiteral("%1 satır okundu%2.")
                    .arg(sonuc.size())
                    .arg(hatali > 0
                             ? QStringLiteral(", %1 satır atlandı (ad yok)").arg(hatali)
                             : QString());
    }
    return sonuc;
}
} // namespace

// ---------- Sayfa ----------
OgrenciSayfasi::OgrenciSayfasi(AppConfig* cfg, SupabaseClient* sb, QWidget* parent)
    : QWidget(parent)
    , m_cfg(cfg)
    , m_sb(sb)
{
    auto* kolon = new QVBoxLayout(this);

    auto* ust = new QHBoxLayout;
    auto* btnYeni = new QPushButton(QStringLiteral("Yeni Öğrenci"), this);
    auto* btnDuzenle = new QPushButton(QStringLiteral("Düzenle"), this);
    auto* btnSil = new QPushButton(QStringLiteral("Sil"), this);
    auto* btnKod = new QPushButton(QStringLiteral("Veli Kodu Üret"), this);
    auto* btnEokul = new QPushButton(QStringLiteral("e-Okul'dan Aktar…"), this);
    auto* btnYenile = new QPushButton(QStringLiteral("Yenile"), this);
    ust->addWidget(btnYeni);
    ust->addWidget(btnDuzenle);
    ust->addWidget(btnSil);
    ust->addSpacing(16);
    ust->addWidget(btnKod);
    ust->addWidget(btnEokul);
    ust->addStretch();
    ust->addWidget(btnYenile);
    kolon->addLayout(ust);

    m_tablo = new QTableWidget(this);
    m_tablo->setColumnCount(6);
    m_tablo->setHorizontalHeaderLabels({QStringLiteral("No"), QStringLiteral("Ad Soyad"),
                                        QStringLiteral("Sınıf"), QStringLiteral("Veli Adı"),
                                        QStringLiteral("Veli Tel"),
                                        QStringLiteral("Veli Kodu")});
    m_tablo->horizontalHeader()->setStretchLastSection(false);
    m_tablo->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_tablo->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tablo->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tablo->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tablo->setAlternatingRowColors(true);
    kolon->addWidget(m_tablo, 1);

    m_durum = new QLabel(this);
    kolon->addWidget(m_durum);

    connect(btnYeni, &QPushButton::clicked, this, [this] { dialogAc(nullptr); });
    connect(btnDuzenle, &QPushButton::clicked, this, [this] {
        Ogrenci o;
        if (secili(o))
            dialogAc(&o);
        else
            QMessageBox::information(this, QStringLiteral("Öğrenciler"),
                                     QStringLiteral("Bir öğrenci seçin."));
    });
    connect(btnSil, &QPushButton::clicked, this, &OgrenciSayfasi::sil);
    connect(btnKod, &QPushButton::clicked, this, &OgrenciSayfasi::kodUret);
    connect(btnEokul, &QPushButton::clicked, this, &OgrenciSayfasi::eOkulAktar);
    connect(btnYenile, &QPushButton::clicked, this, &OgrenciSayfasi::yenile);

    connect(m_tablo, &QTableWidget::cellDoubleClicked, this, [this](int, int) {
        Ogrenci o;
        if (secili(o))
            dialogAc(&o);
    });
}

void OgrenciSayfasi::yenile()
{
    yukle();
}

void OgrenciSayfasi::yukle()
{
    QString yol = QStringLiteral("students?select=*&order=sinif,ad");
    if (!m_cfg->kurumKodu.isEmpty())
        yol += QStringLiteral("&kurum_kodu=eq.") + urlKodla(m_cfg->kurumKodu);

    m_sb->get(yol, [this](bool ok, const QJsonDocument& doc, const QString& hata) {
        if (!ok) {
            m_durum->setText(QStringLiteral("Yükleme hatası: %1").arg(hata));
            return;
        }
        m_liste.clear();
        const auto arr = doc.array();
        for (const auto& v : arr) {
            const auto o = v.toObject();
            Ogrenci s;
            s.id = o.value(QLatin1String("id")).toString();
            s.no = o.value(QLatin1String("ogrenci_no")).toString();
            s.tc = o.value(QLatin1String("tc_no")).toString();
            s.ad = o.value(QLatin1String("ad")).toString();
            s.sinif = o.value(QLatin1String("sinif")).toString();
            s.veliAdi = o.value(QLatin1String("veli_adi")).toString();
            s.veliTel = o.value(QLatin1String("veli_tel")).toString();
            s.veliKod = o.value(QLatin1String("veli_kod")).toString();
            s.pinHash = o.value(QLatin1String("veli_pin_hash")).toString();
            m_liste.append(s);
        }
        m_tablo->setRowCount(0);
        m_tablo->setRowCount(m_liste.size());
        for (int i = 0; i < m_liste.size(); ++i) {
            const auto& s = m_liste.at(i);
            auto* ilk = new QTableWidgetItem(s.no);
            ilk->setData(Qt::UserRole, s.id);
            m_tablo->setItem(i, 0, ilk);
            m_tablo->setItem(i, 1, new QTableWidgetItem(s.ad));
            m_tablo->setItem(i, 2, new QTableWidgetItem(s.sinif));
            m_tablo->setItem(i, 3, new QTableWidgetItem(s.veliAdi));
            m_tablo->setItem(i, 4, new QTableWidgetItem(s.veliTel));
            m_tablo->setItem(i, 5, new QTableWidgetItem(s.veliKod));
        }
        m_durum->setText(QStringLiteral("%1 öğrenci").arg(m_liste.size()));
    });
}

bool OgrenciSayfasi::secili(Ogrenci& out) const
{
    const int r = m_tablo->currentRow();
    if (r < 0 || r >= m_liste.size())
        return false;
    out = m_liste.at(r);
    return true;
}

// ---------- Ekleme / düzenleme ----------
void OgrenciSayfasi::dialogAc(const Ogrenci* mevcut)
{
    QDialog dlg(this);
    dlg.setWindowTitle(mevcut ? QStringLiteral("Öğrenciyi Düzenle")
                              : QStringLiteral("Yeni Öğrenci"));
    auto* form = new QFormLayout(&dlg);

    auto* no = new QLineEdit(mevcut ? mevcut->no : QString(), &dlg);
    auto* ad = new QLineEdit(mevcut ? mevcut->ad : QString(), &dlg);
    auto* sinif = new QLineEdit(mevcut ? mevcut->sinif : QString(), &dlg);
    auto* veliAdi = new QLineEdit(mevcut ? mevcut->veliAdi : QString(), &dlg);
    auto* veliTel = new QLineEdit(mevcut ? mevcut->veliTel : QString(), &dlg);
    auto* veliKod = new QLineEdit(mevcut ? mevcut->veliKod : QString(), &dlg);
    veliKod->setPlaceholderText(QStringLiteral("8 haneli veli giriş kodu"));

    auto* kodUretBtn = new QPushButton(QStringLiteral("Üret"), &dlg);
    auto* kodSatir = new QHBoxLayout;
    kodSatir->addWidget(veliKod, 1);
    kodUretBtn->setFixedWidth(70);
    kodSatir->addWidget(kodUretBtn);

    auto* pin = new QLineEdit(&dlg);
    pin->setPlaceholderText(mevcut && !mevcut->pinHash.isEmpty()
                                ? QStringLiteral("Değiştirmek için yazın (4-6 hane)")
                                : QStringLiteral("Boş bırakılırsa PIN istenmez"));
    auto* pinKaldir = new QCheckBox(QStringLiteral("PIN'i kaldır"), &dlg);
    pinKaldir->setVisible(mevcut && !mevcut->pinHash.isEmpty());

    form->addRow(QStringLiteral("Öğrenci No"), no);
    form->addRow(QStringLiteral("Ad Soyad *"), ad);
    form->addRow(QStringLiteral("Sınıf / Şube"), sinif);
    form->addRow(QStringLiteral("Veli Adı"), veliAdi);
    form->addRow(QStringLiteral("Veli Telefon"), veliTel);
    form->addRow(QStringLiteral("Veli Kodu"), kodSatir);
    form->addRow(QStringLiteral("Veli PIN"), pin);
    form->addRow(QString(), pinKaldir);

    auto* butonlar = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(butonlar);
    connect(butonlar, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(butonlar, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(kodUretBtn, &QPushButton::clicked, this, [this, veliKod] {
        QString k;
        do {
            k = veliKoduUret();
        } while ([this, &k] {
            for (const auto& s : m_liste)
                if (s.veliKod == k)
                    return true;
            return false;
        }());
        veliKod->setText(k);
    });

    if (dlg.exec() != QDialog::Accepted)
        return;

    if (ad->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Öğrenciler"),
                             QStringLiteral("Ad Soyad alanı zorunludur."));
        return;
    }

    QJsonObject satir;
    satir.insert(QLatin1String("ogrenci_no"), no->text().trimmed());
    satir.insert(QLatin1String("ad"), ad->text().trimmed());
    satir.insert(QLatin1String("sinif"), sinif->text().trimmed());
    satir.insert(QLatin1String("veli_adi"), veliAdi->text().trimmed());
    satir.insert(QLatin1String("veli_tel"), veliTel->text().trimmed());
    satir.insert(QLatin1String("veli_kod"),
                 veliKod->text().trimmed().isEmpty() ? QJsonValue(QJsonValue::Null)
                                                     : QJsonValue(veliKod->text().trimmed()));
    if (!m_cfg->kurumKodu.isEmpty())
        satir.insert(QLatin1String("kurum_kodu"), m_cfg->kurumKodu);

    const QString pinMetin = pin->text().trimmed();
    if (pinKaldir->isChecked())
        satir.insert(QLatin1String("veli_pin_hash"), QJsonValue(QJsonValue::Null));
    else if (!pinMetin.isEmpty())
        satir.insert(QLatin1String("veli_pin_hash"), sha256Hex(pinMetin));

    auto bitir = [this](bool ok, const QString& hata) {
        if (!ok)
            QMessageBox::warning(this, QStringLiteral("Öğrenciler"), hata);
        yenile();
    };

    if (mevcut)
        m_sb->patch(QStringLiteral("students?id=eq.") + urlKodla(mevcut->id),
                    QJsonDocument(satir),
                    [bitir](bool ok, const QJsonDocument&, const QString& e) { bitir(ok, e); });
    else
        m_sb->post(QStringLiteral("students"), QJsonDocument(satir),
                   [bitir](bool ok, const QJsonDocument&, const QString& e) { bitir(ok, e); });
}

void OgrenciSayfasi::sil()
{
    Ogrenci o;
    if (!secili(o)) {
        QMessageBox::information(this, QStringLiteral("Öğrenciler"),
                                 QStringLiteral("Bir öğrenci seçin."));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("Sil"),
                              QStringLiteral("\"%1\" silinsin mi? Bu işlem yoklama kayıtlarını "
                                           "da siler.")
                                  .arg(o.ad))
        != QMessageBox::Yes)
        return;
    m_sb->del(QStringLiteral("students?id=eq.") + urlKodla(o.id),
              [this](bool ok, const QJsonDocument&, const QString& hata) {
                  if (!ok)
                      QMessageBox::warning(this, QStringLiteral("Öğrenciler"), hata);
                  yenile();
              });
}

void OgrenciSayfasi::kodUret()
{
    Ogrenci o;
    if (!secili(o)) {
        QMessageBox::information(this, QStringLiteral("Öğrenciler"),
                                 QStringLiteral("Bir öğrenci seçin."));
        return;
    }
    QString k;
    do {
        k = veliKoduUret();
    } while ([this, &k] {
        for (const auto& s : m_liste)
            if (s.veliKod == k)
                return true;
        return false;
    }());

    QJsonObject satir;
    satir.insert(QLatin1String("veli_kod"), k);
    m_sb->patch(QStringLiteral("students?id=eq.") + urlKodla(o.id), QJsonDocument(satir),
                [this, k](bool ok, const QJsonDocument&, const QString& hata) {
                    if (!ok)
                        QMessageBox::warning(this, QStringLiteral("Öğrenciler"), hata);
                    else
                        QMessageBox::information(
                            this, QStringLiteral("Veli Kodu"),
                            QStringLiteral("Yeni veli kodu: %1\n\nÖğrenci velisine "
                                         "iletmeyi unutmayın.")
                                .arg(k));
                    yenile();
                });
}

// ---------- e-Okul aktarımı ----------
void OgrenciSayfasi::eOkulAktar()
{
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("e-Okul'dan Öğrenci Aktar"));
    dlg.resize(780, 600);

    auto* kolon = new QVBoxLayout(&dlg);
    auto* ust = new QHBoxLayout;
    auto* sinifAlani = new QLineEdit(&dlg);
    sinifAlani->setPlaceholderText(QStringLiteral("örn. 5-A (liste yoksa)"));
    sinifAlani->setFixedWidth(160);
    auto* kodChk = new QCheckBox(QStringLiteral("Veli kodu üret"), &dlg);
    kodChk->setChecked(true);
    ust->addWidget(new QLabel(QStringLiteral("Sınıf/Şube:"), &dlg));
    ust->addWidget(sinifAlani);
    ust->addSpacing(16);
    ust->addWidget(kodChk);
    ust->addStretch();
    kolon->addLayout(ust);

    kolon->addWidget(new QLabel(
        QStringLiteral("e-Okul'da sınıf listesini seçip kopyalayın (Ctrl+C) ve buraya "
                       "yapıştırın (Ctrl+V):"),
        &dlg));

    auto* yapistir = new QPlainTextEdit(&dlg);
    kolon->addWidget(yapistir, 1);

    auto* onizleme = new QTableWidget(&dlg);
    onizleme->setColumnCount(4);
    onizleme->setHorizontalHeaderLabels({QStringLiteral("No"), QStringLiteral("TC"),
                                         QStringLiteral("Ad Soyad"),
                                         QStringLiteral("Sınıf")});
    onizleme->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    onizleme->setEditTriggers(QAbstractItemView::NoEditTriggers);
    onizleme->setSelectionMode(QAbstractItemView::NoSelection);
    kolon->addWidget(onizleme, 1);

    auto* bilgi = new QLabel(&dlg);
    kolon->addWidget(bilgi);

    auto* butonlar = new QDialogButtonBox(&dlg);
    auto* btnAktar = butonlar->addButton(QStringLiteral("Aktar"), QDialogButtonBox::AcceptRole);
    butonlar->addButton(QStringLiteral("Kapat"), QDialogButtonBox::RejectRole);
    kolon->addWidget(butonlar);
    connect(butonlar, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    QVector<ESatir> bulunan;
    auto ayristir = [&] {
        QString not_;
        bulunan = eOkulAyristir(yapistir->toPlainText(), sinifAlani->text().trimmed(), &not_);
        onizleme->setRowCount(0);
        onizleme->setRowCount(bulunan.size());
        for (int i = 0; i < bulunan.size(); ++i) {
            const auto& e = bulunan.at(i);
            onizleme->setItem(i, 0, new QTableWidgetItem(e.no));
            onizleme->setItem(i, 1, new QTableWidgetItem(e.tc));
            onizleme->setItem(i, 2, new QTableWidgetItem(e.ad));
            onizleme->setItem(i, 3, new QTableWidgetItem(e.sinif));
        }
        bilgi->setText(not_);
    };
    connect(yapistir, &QPlainTextEdit::textChanged, &dlg, ayristir);
    connect(sinifAlani, &QLineEdit::textChanged, &dlg, ayristir);

    // Aktar akışı: diyalog kapanırsa dijital işaretçilerle korunur —
    // yanıt gecikmeli gelirse (ör. ağ yavaşsa) çökme olmaz.
    QPointer<QDialog> kalkan(&dlg);
    QPointer<QLabel> bilgiP(bilgi);
    QPointer<QPushButton> aktarP(btnAktar);
    QPointer<QCheckBox> kodP(kodChk);
    connect(btnAktar, &QPushButton::clicked, &dlg,
            [this, bulunan, kalkan, bilgiP, aktarP, kodP] {
                if (!kalkan || !bilgiP || !aktarP)
                    return;
                if (bulunan.isEmpty()) {
                    bilgiP->setText(QStringLiteral("Önce listeyi yapıştırın."));
                    return;
                }
                aktarP->setEnabled(false);
                bilgiP->setText(QStringLiteral("Aktarılıyor…"));

                // Mevcut öğrenci numaraları (aynı sınıfta tekrar eklememek için)
                m_sb->get(QStringLiteral("students?select=sinif,ogrenci_no,veli_kod"),
                          [this, bulunan, kalkan, bilgiP, aktarP, kodP](
                              bool ok, const QJsonDocument& doc, const QString& hata) {
                    if (!kalkan || !bilgiP || !aktarP)
                        return;
                    if (!ok) {
                        bilgiP->setText(QStringLiteral("Hata: %1").arg(hata));
                        aktarP->setEnabled(true);
                        return;
                    }
                    QSet<QString> mevcut;
                    QSet<QString> kodlar;
                    if (doc.isArray()) {
                        for (const auto& v : doc.array()) {
                            const auto o = v.toObject();
                            const QString no = o.value(QLatin1String("ogrenci_no")).toString();
                            const QString snf = o.value(QLatin1String("sinif")).toString();
                            if (!no.isEmpty())
                                mevcut.insert(snf + QLatin1Char('|') + no);
                            const QString vk = o.value(QLatin1String("veli_kod")).toString();
                            if (!vk.isEmpty())
                                kodlar.insert(vk);
                        }
                    }

                    QJsonArray ekle;
                    int varAtlanan = 0;
                    for (const auto& e : bulunan) {
                        const QString anahtar = e.sinif + QLatin1Char('|') + e.no;
                        if (!e.no.isEmpty() && mevcut.contains(anahtar)) {
                            ++varAtlanan;
                            continue;
                        }
                        QJsonObject s;
                        s.insert(QLatin1String("ad"), e.ad);
                        s.insert(QLatin1String("sinif"), e.sinif);
                        if (!e.no.isEmpty())
                            s.insert(QLatin1String("ogrenci_no"), e.no);
                        if (!e.tc.isEmpty())
                            s.insert(QLatin1String("tc_no"), e.tc);
                        if (!m_cfg->kurumKodu.isEmpty())
                            s.insert(QLatin1String("kurum_kodu"), m_cfg->kurumKodu);
                        if (kodP && kodP->isChecked()) {
                            QString k;
                            do {
                                k = veliKoduUret();
                            } while (kodlar.contains(k));
                            kodlar.insert(k);
                            s.insert(QLatin1String("veli_kod"), k);
                        }
                        ekle.append(s);
                    }

                    if (ekle.isEmpty()) {
                        bilgiP->setText(
                            QStringLiteral("Yeni öğrenci yok — %1 kayıt zaten var.")
                                .arg(varAtlanan));
                        aktarP->setEnabled(true);
                        yenile();
                        return;
                    }

                    m_sb->post(QStringLiteral("students"), QJsonDocument(ekle),
                               [this, ekle, varAtlanan, kalkan, bilgiP, aktarP](
                                   bool ok2, const QJsonDocument&, const QString& hata2) {
                                   if (!kalkan || !bilgiP || !aktarP)
                                       return;
                                   if (!ok2) {
                                       bilgiP->setText(QStringLiteral("Hata: %1").arg(hata2));
                                       aktarP->setEnabled(true);
                                       return;
                                   }
                                   bilgiP->setText(
                                       QStringLiteral("%1 öğrenci eklendi, %2 kayıt zaten "
                                                    "var.")
                                           .arg(ekle.size())
                                           .arg(varAtlanan));
                                   aktarP->setEnabled(true);
                                   yenile();
                               });
                });
            });

    dlg.exec();
}
