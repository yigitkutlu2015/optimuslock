#include "NobetSayfasi.h"

#include <QComboBox>
#include <QCheckBox>
#include <QDateEdit>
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
#include <QSet>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include "Ortak.h"
#include "supabase/SupabaseClient.h"

NobetSayfasi::NobetSayfasi(AppConfig* cfg, SupabaseClient* sb, QWidget* parent)
    : QWidget(parent)
    , m_cfg(cfg)
    , m_sb(sb)
{
    auto* ana = new QHBoxLayout(this);

    // ---- Sol: öğretmenler ----
    auto* sol = new QVBoxLayout;
    sol->addWidget(new QLabel(QStringLiteral("Öğretmenler"), this));
    auto* solBtn = new QHBoxLayout;
    auto* btnYeni = new QPushButton(QStringLiteral("Yeni"), this);
    auto* btnDuz = new QPushButton(QStringLiteral("Düzenle"), this);
    auto* btnSil = new QPushButton(QStringLiteral("Sil"), this);
    auto* btnYukari = new QPushButton(QStringLiteral("↑"), this);
    auto* btnAsagi = new QPushButton(QStringLiteral("↓"), this);
    btnYukari->setFixedWidth(34);
    btnAsagi->setFixedWidth(34);
    btnYukari->setToolTip(QStringLiteral("Nöbet sırasını yukarı al"));
    btnAsagi->setToolTip(QStringLiteral("Nöbet sırasını aşağı al"));
    solBtn->addWidget(btnYeni);
    solBtn->addWidget(btnDuz);
    solBtn->addWidget(btnSil);
    solBtn->addStretch();
    solBtn->addWidget(btnYukari);
    solBtn->addWidget(btnAsagi);
    sol->addLayout(solBtn);

    m_ogretmenTablo = new QTableWidget(this);
    m_ogretmenTablo->setColumnCount(3);
    m_ogretmenTablo->setHorizontalHeaderLabels(
        {QStringLiteral("Ad Soyad"), QStringLiteral("Branş"), QStringLiteral("Aktif")});
    m_ogretmenTablo->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_ogretmenTablo->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_ogretmenTablo->setSelectionMode(QAbstractItemView::SingleSelection);
    m_ogretmenTablo->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_ogretmenTablo->setAlternatingRowColors(true);
    sol->addWidget(m_ogretmenTablo, 1);
    ana->addLayout(sol, 1);

    // ---- Sağ: görevler ----
    auto* sag = new QVBoxLayout;
    auto* tarihSatir = new QHBoxLayout;
    tarihSatir->addWidget(new QLabel(QStringLiteral("Tarih:"), this));
    m_tarih = new QDateEdit(QDate::currentDate(), this);
    m_tarih->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    m_tarih->setCalendarPopup(true);
    tarihSatir->addWidget(m_tarih);
    auto* btnYukle = new QPushButton(QStringLiteral("Görevleri Yenile"), this);
    tarihSatir->addWidget(btnYukle);
    tarihSatir->addStretch();
    sag->addLayout(tarihSatir);

    auto* gorevBtn = new QHBoxLayout;
    auto* btnDagit = new QPushButton(QStringLiteral("Otomatik Dağıt"), this);
    auto* btnGorevSil = new QPushButton(QStringLiteral("Seçileni Sil"), this);
    auto* btnTemizle = new QPushButton(QStringLiteral("Tarihi Temizle"), this);
    gorevBtn->addWidget(btnDagit);
    gorevBtn->addWidget(btnGorevSil);
    gorevBtn->addWidget(btnTemizle);
    gorevBtn->addStretch();
    sag->addLayout(gorevBtn);

    m_gorevTablo = new QTableWidget(this);
    m_gorevTablo->setColumnCount(4);
    m_gorevTablo->setHorizontalHeaderLabels(
        {QStringLiteral("Öğretmen"), QStringLiteral("Yer"), QStringLiteral("Saat"),
         QStringLiteral("Not")});
    m_gorevTablo->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_gorevTablo->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_gorevTablo->setSelectionMode(QAbstractItemView::SingleSelection);
    m_gorevTablo->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_gorevTablo->setAlternatingRowColors(true);
    sag->addWidget(m_gorevTablo, 1);

    m_durum = new QLabel(this);
    sag->addWidget(m_durum);
    ana->addLayout(sag, 1);

    connect(btnYeni, &QPushButton::clicked, this, [this] { ogretmenDialog(nullptr); });
    connect(btnDuz, &QPushButton::clicked, this, [this] {
        const int r = m_ogretmenTablo->currentRow();
        if (r < 0 || r >= m_ogretmenler.size()) {
            QMessageBox::information(this, QStringLiteral("Nöbet"),
                                     QStringLiteral("Bir öğretmen seçin."));
            return;
        }
        ogretmenDialog(&m_ogretmenler.at(r));
    });
    connect(btnSil, &QPushButton::clicked, this, &NobetSayfasi::ogretmenSil);
    connect(btnYukari, &QPushButton::clicked, this, [this] { siraKaydir(true); });
    connect(btnAsagi, &QPushButton::clicked, this, [this] { siraKaydir(false); });
    connect(btnYukle, &QPushButton::clicked, this, &NobetSayfasi::gorevleriYukle);
    connect(btnDagit, &QPushButton::clicked, this, &NobetSayfasi::otomatikDagit);
    connect(btnGorevSil, &QPushButton::clicked, this, &NobetSayfasi::gorevSil);
    connect(btnTemizle, &QPushButton::clicked, this, &NobetSayfasi::tarihiTemizle);
    connect(m_tarih, &QDateEdit::dateChanged, this, [this] { gorevleriYukle(); });
}

void NobetSayfasi::yenile()
{
    ogretmenleriYukle();
    gorevleriYukle();
}

void NobetSayfasi::ogretmenleriYukle()
{
    QString yol = QStringLiteral("nobet_ogretmen?select=*&order=sira,ad");
    if (!m_cfg->kurumKodu.isEmpty())
        yol += QStringLiteral("&kurum_kodu=eq.") + urlKodla(m_cfg->kurumKodu);

    m_sb->get(yol, [this](bool ok, const QJsonDocument& doc, const QString& hata) {
        if (!ok) {
            m_durum->setText(QStringLiteral("Öğretmen yükleme hatası: %1").arg(hata));
            return;
        }
        m_ogretmenler.clear();
        for (const auto& v : doc.array()) {
            const auto o = v.toObject();
            Ogretmen t;
            t.id = o.value(QLatin1String("id")).toString();
            t.ad = o.value(QLatin1String("ad")).toString();
            t.brans = o.value(QLatin1String("brans")).toString();
            t.aktif = o.value(QLatin1String("aktif")).toBool(true);
            t.sira = o.value(QLatin1String("sira")).toInt();
            m_ogretmenler.append(t);
        }
        m_ogretmenTablo->setRowCount(0);
        m_ogretmenTablo->setRowCount(m_ogretmenler.size());
        for (int i = 0; i < m_ogretmenler.size(); ++i) {
            const auto& t = m_ogretmenler.at(i);
            auto* ad = new QTableWidgetItem(t.ad);
            ad->setData(Qt::UserRole, t.id);
            m_ogretmenTablo->setItem(i, 0, ad);
            m_ogretmenTablo->setItem(i, 1, new QTableWidgetItem(t.brans));
            m_ogretmenTablo->setItem(
                i, 2, new QTableWidgetItem(t.aktif ? QStringLiteral("Evet")
                                                   : QStringLiteral("Hayır")));
        }
    });
}

void NobetSayfasi::gorevleriYukle()
{
    QString yol = QStringLiteral(
                      "nobet_gorev?select=*,nobet_ogretmen(ad)&tarih=eq.%1&order=nobet_ogretmen(ad)")
                      .arg(tarihISO(m_tarih->date()));
    if (!m_cfg->kurumKodu.isEmpty())
        yol += QStringLiteral("&kurum_kodu=eq.") + urlKodla(m_cfg->kurumKodu);

    m_sb->get(yol, [this](bool ok, const QJsonDocument& doc, const QString& hata) {
        if (!ok) {
            m_durum->setText(QStringLiteral("Görev yükleme hatası: %1").arg(hata));
            return;
        }
        m_gorevTablo->setRowCount(0);
        const auto arr = doc.array();
        m_gorevTablo->setRowCount(arr.size());
        for (int i = 0; i < arr.size(); ++i) {
            const auto o = arr.at(i).toObject();
            auto* ilk = new QTableWidgetItem(
                o.value(QLatin1String("nobet_ogretmen")).toObject()
                    .value(QLatin1String("ad"))
                    .toString());
            ilk->setData(Qt::UserRole, o.value(QLatin1String("id")).toString());
            m_gorevTablo->setItem(i, 0, ilk);
            m_gorevTablo->setItem(i, 1,
                                  new QTableWidgetItem(o.value(QLatin1String("yer")).toString()));
            const QString saat =
                o.value(QLatin1String("baslangic")).toString() + QLatin1Char('-')
                + o.value(QLatin1String("bitis")).toString();
            m_gorevTablo->setItem(i, 2, new QTableWidgetItem(saat));
            m_gorevTablo->setItem(i, 3,
                                  new QTableWidgetItem(o.value(QLatin1String("notlar")).toString()));
        }
        m_durum->setText(QStringLiteral("%1 görev").arg(arr.size()));
    });
}

void NobetSayfasi::ogretmenDialog(const Ogretmen* mevcut)
{
    QDialog dlg(this);
    dlg.setWindowTitle(mevcut ? QStringLiteral("Öğretmeni Düzenle")
                              : QStringLiteral("Yeni Öğretmen"));
    auto* form = new QFormLayout(&dlg);
    auto* ad = new QLineEdit(mevcut ? mevcut->ad : QString(), &dlg);
    auto* brans = new QLineEdit(mevcut ? mevcut->brans : QString(), &dlg);
    auto* aktif = new QCheckBox(&dlg);
    aktif->setChecked(mevcut ? mevcut->aktif : true);
    form->addRow(QStringLiteral("Ad Soyad *"), ad);
    form->addRow(QStringLiteral("Branş"), brans);
    form->addRow(QStringLiteral("Nöbete girer"), aktif);

    auto* butonlar =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(butonlar);
    connect(butonlar, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(butonlar, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return;
    if (ad->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Nöbet"),
                             QStringLiteral("Ad Soyad alanı zorunludur."));
        return;
    }

    QJsonObject satir;
    satir.insert(QLatin1String("ad"), ad->text().trimmed());
    satir.insert(QLatin1String("brans"), brans->text().trimmed());
    satir.insert(QLatin1String("aktif"), aktif->isChecked());
    if (!m_cfg->kurumKodu.isEmpty())
        satir.insert(QLatin1String("kurum_kodu"), m_cfg->kurumKodu);

    auto bitir = [this](bool ok, const QString& hata) {
        if (!ok)
            QMessageBox::warning(this, QStringLiteral("Nöbet"), hata);
        yenile();
    };
    if (mevcut)
        m_sb->patch(QStringLiteral("nobet_ogretmen?id=eq.") + urlKodla(mevcut->id),
                    QJsonDocument(satir),
                    [bitir](bool ok, const QJsonDocument&, const QString& e) { bitir(ok, e); });
    else {
        satir.insert(QLatin1String("sira"), static_cast<int>(m_ogretmenler.size()));
        m_sb->post(QStringLiteral("nobet_ogretmen"), QJsonDocument(satir),
                   [bitir](bool ok, const QJsonDocument&, const QString& e) { bitir(ok, e); });
    }
}

void NobetSayfasi::ogretmenSil()
{
    const int r = m_ogretmenTablo->currentRow();
    if (r < 0 || r >= m_ogretmenler.size()) {
        QMessageBox::information(this, QStringLiteral("Nöbet"),
                                 QStringLiteral("Bir öğretmen seçin."));
        return;
    }
    const auto& t = m_ogretmenler.at(r);
    if (QMessageBox::question(this, QStringLiteral("Sil"),
                              QStringLiteral("\"%1\" silinsin mi? Görevleri de silinir.")
                                  .arg(t.ad))
        != QMessageBox::Yes)
        return;
    m_sb->del(QStringLiteral("nobet_ogretmen?id=eq.") + urlKodla(t.id),
              [this](bool ok, const QJsonDocument&, const QString& hata) {
                  if (!ok)
                      QMessageBox::warning(this, QStringLiteral("Nöbet"), hata);
                  yenile();
              });
}

void NobetSayfasi::siraKaydir(bool yukari)
{
    const int r = m_ogretmenTablo->currentRow();
    const int hedef = yukari ? r - 1 : r + 1;
    if (r < 0 || hedef < 0 || hedef >= m_ogretmenler.size())
        return;

    const QString idA = m_ogretmenler.at(r).id;
    const QString idB = m_ogretmenler.at(hedef).id;
    const int siraA = m_ogretmenler.at(r).sira;
    const int siraB = m_ogretmenler.at(hedef).sira;

    QJsonObject a;
    a.insert(QLatin1String("sira"), siraB);
    QJsonObject b;
    b.insert(QLatin1String("sira"), siraA);

    m_sb->patch(QStringLiteral("nobet_ogretmen?id=eq.") + urlKodla(idA), QJsonDocument(a),
                [this, idB, b, siraA](bool ok, const QJsonDocument&, const QString&) {
                    if (!ok) {
                        yenile();
                        return;
                    }
                    m_sb->patch(QStringLiteral("nobet_ogretmen?id=eq.") + urlKodla(idB),
                                QJsonDocument(b),
                                [this, siraA](bool, const QJsonDocument&, const QString&) {
                                    Q_UNUSED(siraA);
                                    ogretmenleriYukle();
                                });
                });
}

void NobetSayfasi::otomatikDagit()
{
    if (m_ogretmenler.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Nöbet"),
                                 QStringLiteral("Önce öğretmen ekleyin."));
        return;
    }
    const QString tarih = tarihISO(m_tarih->date());
    const QString kurum = m_cfg->kurumKodu;

    // O tarihte mevcut görevler
    m_sb->get(QStringLiteral("nobet_gorev?select=ogretmen_id&tarih=eq.") + tarih
                  + (kurum.isEmpty() ? QString()
                                     : QStringLiteral("&kurum_kodu=eq.") + urlKodla(kurum)),
              [this, tarih, kurum](bool ok, const QJsonDocument& doc, const QString& hata) {
                  if (!ok) {
                      QMessageBox::warning(this, QStringLiteral("Nöbet"), hata);
                      return;
                  }
                  QSet<QString> atanmis;
                  for (const auto& v : doc.array())
                      atanmis.insert(v.toObject().value(QLatin1String("ogretmen_id")).toString());

                  // Ayarlar: günlük görev sayısı, sıradaki öğretmen indeksi, yer
                  ayarlariOku(m_sb, kurum, [this, tarih, kurum, atanmis](
                                               const QMap<QString, QString>& ayar) {
                      const int gunluk =
                          qBound(1, ayar.value(QStringLiteral("nobet.gunluk"), QStringLiteral("2")).toInt(), 20);
                      const int sonIndex =
                          ayar.value(QStringLiteral("nobet.son_index"), QStringLiteral("-1")).toInt();
                      const QString yer =
                          ayar.value(QStringLiteral("nobet.yer"), QStringLiteral("Giriş"));

                      // Sıraya göre aktif öğretmenler
                      QVector<const Ogretmen*> sirali;
                      for (const auto& t : m_ogretmenler)
                          if (t.aktif)
                              sirali.append(&t);
                      if (sirali.isEmpty()) {
                          QMessageBox::information(
                              this, QStringLiteral("Nöbet"),
                              QStringLiteral("Aktif öğretmen yok."));
                          return;
                      }

                      QJsonArray ekle;
                      int alindi = 0;
                      int sonYeni = sonIndex;
                      for (int adim = 0; adim < sirali.size() && alindi < gunluk; ++adim) {
                          const int idx = (sonIndex + 1 + adim) % sirali.size();
                          const Ogretmen* t = sirali.at(idx);
                          if (atanmis.contains(t->id))
                              continue;
                          QJsonObject g;
                          g.insert(QLatin1String("tarih"), tarih);
                          g.insert(QLatin1String("ogretmen_id"), t->id);
                          g.insert(QLatin1String("baslangic"), QStringLiteral("08:00"));
                          g.insert(QLatin1String("bitis"), QStringLiteral("17:00"));
                          g.insert(QLatin1String("yer"), yer);
                          if (!kurum.isEmpty())
                              g.insert(QLatin1String("kurum_kodu"), kurum);
                          ekle.append(g);
                          sonYeni = idx;
                          ++alindi;
                      }

                      if (ekle.isEmpty()) {
                          QMessageBox::information(
                              this, QStringLiteral("Nöbet"),
                              QStringLiteral("Bu tarihe atanacak öğretmen kalmadı "
                                           "(hepsi zaten görevli)."));
                          return;
                      }

                      m_sb->post(QStringLiteral("nobet_gorev"), QJsonDocument(ekle),
                                 [this, kurum, sonYeni](bool ok2, const QJsonDocument&,
                                                       const QString& hata2) {
                                     if (ok2) {
                                         // Sıradaki dağıtım için indeksi sakla
                                         ayarYaz(m_sb, kurum, QStringLiteral("nobet.son_index"),
                                                 QString::number(sonYeni));
                                     } else {
                                         QMessageBox::warning(this, QStringLiteral("Nöbet"),
                                                              hata2);
                                     }
                                     gorevleriYukle();
                                 });
                  });
              });
}

void NobetSayfasi::gorevSil()
{
    const int r = m_gorevTablo->currentRow();
    if (r < 0) {
        QMessageBox::information(this, QStringLiteral("Nöbet"),
                                 QStringLiteral("Bir görev seçin."));
        return;
    }
    const QString id = m_gorevTablo->item(r, 0)->data(Qt::UserRole).toString();
    m_sb->del(QStringLiteral("nobet_gorev?id=eq.") + urlKodla(id),
              [this](bool ok, const QJsonDocument&, const QString& hata) {
                  if (!ok)
                      QMessageBox::warning(this, QStringLiteral("Nöbet"), hata);
                  gorevleriYukle();
              });
}

void NobetSayfasi::tarihiTemizle()
{
    if (QMessageBox::question(this, QStringLiteral("Nöbet"),
                              QStringLiteral("%1 tarihli bütün görevler silinsin mi?")
                                  .arg(m_tarih->date().toString(QStringLiteral("dd.MM.yyyy"))))
        != QMessageBox::Yes)
        return;
    QString yol = QStringLiteral("nobet_gorev?tarih=eq.") + tarihISO(m_tarih->date());
    if (!m_cfg->kurumKodu.isEmpty())
        yol += QStringLiteral("&kurum_kodu=eq.") + urlKodla(m_cfg->kurumKodu);
    m_sb->del(yol, [this](bool ok, const QJsonDocument&, const QString& hata) {
        if (!ok)
            QMessageBox::warning(this, QStringLiteral("Nöbet"), hata);
        gorevleriYukle();
    });
}
