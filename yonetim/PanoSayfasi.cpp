#include "PanoSayfasi.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include "Ortak.h"
#include "supabase/SupabaseClient.h"

PanoSayfasi::PanoSayfasi(AppConfig* cfg, SupabaseClient* sb, QWidget* parent)
    : QWidget(parent)
    , m_cfg(cfg)
    , m_sb(sb)
{
    auto* kolon = new QVBoxLayout(this);

    auto* ust = new QHBoxLayout;
    auto* btnYeni = new QPushButton(QStringLiteral("Yeni Duyuru"), this);
    auto* btnDuz = new QPushButton(QStringLiteral("Düzenle"), this);
    auto* btnSil = new QPushButton(QStringLiteral("Sil"), this);
    auto* btnYenile = new QPushButton(QStringLiteral("Yenile"), this);
    ust->addWidget(btnYeni);
    ust->addWidget(btnDuz);
    ust->addWidget(btnSil);
    ust->addStretch();
    ust->addWidget(btnYenile);
    kolon->addLayout(ust);

    m_tablo = new QTableWidget(this);
    m_tablo->setColumnCount(6);
    m_tablo->setHorizontalHeaderLabels({QStringLiteral("Başlık"), QStringLiteral("Tip"),
                                        QStringLiteral("Başlangıç"), QStringLiteral("Bitiş"),
                                        QStringLiteral("Aktif"), QStringLiteral("Sıra")});
    m_tablo->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tablo->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tablo->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tablo->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tablo->setAlternatingRowColors(true);
    kolon->addWidget(m_tablo, 1);

    m_durum = new QLabel(this);
    kolon->addWidget(m_durum);

    connect(btnYeni, &QPushButton::clicked, this, [this] { dialogAc(nullptr); });
    connect(btnDuz, &QPushButton::clicked, this, [this] {
        Duyuru d;
        if (secili(d))
            dialogAc(&d);
        else
            QMessageBox::information(this, QStringLiteral("Pano"),
                                     QStringLiteral("Bir duyuru seçin."));
    });
    connect(btnSil, &QPushButton::clicked, this, &PanoSayfasi::sil);
    connect(btnYenile, &QPushButton::clicked, this, &PanoSayfasi::yenile);
    connect(m_tablo, &QTableWidget::cellDoubleClicked, this, [this](int, int) {
        Duyuru d;
        if (secili(d))
            dialogAc(&d);
    });
}

void PanoSayfasi::yenile()
{
    yukle();
}

void PanoSayfasi::yukle()
{
    QString yol = QStringLiteral("pano_duyuru?select=*&order=sira,created_at.desc");
    if (!m_cfg->kurumKodu.isEmpty())
        yol += QStringLiteral("&kurum_kodu=eq.") + urlKodla(m_cfg->kurumKodu);

    m_sb->get(yol, [this](bool ok, const QJsonDocument& doc, const QString& hata) {
        if (!ok) {
            m_durum->setText(QStringLiteral("Yükleme hatası: %1").arg(hata));
            return;
        }
        m_liste.clear();
        for (const auto& v : doc.array()) {
            const auto o = v.toObject();
            Duyuru d;
            d.id = o.value(QLatin1String("id")).toString();
            d.baslik = o.value(QLatin1String("baslik")).toString();
            d.icerik = o.value(QLatin1String("icerik")).toString();
            d.tip = o.value(QLatin1String("tip")).toString();
            d.baslangic = o.value(QLatin1String("baslangic")).toString();
            d.bitis = o.value(QLatin1String("bitis")).toString();
            d.aktif = o.value(QLatin1String("aktif")).toBool(true);
            d.sira = o.value(QLatin1String("sira")).toInt();
            m_liste.append(d);
        }
        m_tablo->setRowCount(0);
        m_tablo->setRowCount(m_liste.size());
        for (int i = 0; i < m_liste.size(); ++i) {
            const auto& d = m_liste.at(i);
            auto* ilk = new QTableWidgetItem(d.baslik);
            ilk->setData(Qt::UserRole, d.id);
            m_tablo->setItem(i, 0, ilk);
            m_tablo->setItem(i, 1, new QTableWidgetItem(d.tip));
            m_tablo->setItem(i, 2, new QTableWidgetItem(d.baslangic));
            m_tablo->setItem(i, 3, new QTableWidgetItem(d.bitis));
            m_tablo->setItem(i, 4,
                             new QTableWidgetItem(d.aktif ? QStringLiteral("Evet")
                                                          : QStringLiteral("Hayır")));
            m_tablo->setItem(i, 5, new QTableWidgetItem(QString::number(d.sira)));
        }
        m_durum->setText(QStringLiteral("%1 duyuru").arg(m_liste.size()));
    });
}

bool PanoSayfasi::secili(Duyuru& out) const
{
    const int r = m_tablo->currentRow();
    if (r < 0 || r >= m_liste.size())
        return false;
    out = m_liste.at(r);
    return true;
}

void PanoSayfasi::dialogAc(const Duyuru* mevcut)
{
    QDialog dlg(this);
    dlg.setWindowTitle(mevcut ? QStringLiteral("Duyuruyu Düzenle")
                              : QStringLiteral("Yeni Duyuru"));
    dlg.resize(560, 460);

    auto* form = new QFormLayout(&dlg);
    auto* baslik = new QLineEdit(mevcut ? mevcut->baslik : QString(), &dlg);
    auto* tip = new QComboBox(&dlg);
    tip->addItems({QStringLiteral("genel"), QStringLiteral("etkinlik"),
                   QStringLiteral("yemek"), QStringLiteral("acil"), QStringLiteral("ders")});
    const int tipIdx = tip->findText(mevcut ? mevcut->tip : QStringLiteral("genel"));
    if (tipIdx >= 0)
        tip->setCurrentIndex(tipIdx);

    auto* icerik = new QPlainTextEdit(mevcut ? mevcut->icerik : QString(), &dlg);
    icerik->setPlaceholderText(QStringLiteral("Duyuru metni (panoda büyük gösterilir)"));

    auto* sinirsiz = new QCheckBox(QStringLiteral("Süresiz göster"), &dlg);
    const bool sinirsizMi = mevcut && mevcut->baslangic.isEmpty() && mevcut->bitis.isEmpty();
    sinirsiz->setChecked(mevcut ? sinirsizMi : true);

    auto* basT = new QDateEdit(QDate::currentDate(), &dlg);
    auto* bitT = new QDateEdit(QDate::currentDate().addDays(7), &dlg);
    for (auto* d : {basT, bitT}) {
        d->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
        d->setCalendarPopup(true);
    }
    if (mevcut && !mevcut->baslangic.isEmpty())
        basT->setDate(QDate::fromString(mevcut->baslangic, Qt::ISODate));
    if (mevcut && !mevcut->bitis.isEmpty())
        bitT->setDate(QDate::fromString(mevcut->bitis, Qt::ISODate));

    auto* tarihSatir = new QHBoxLayout;
    tarihSatir->addWidget(basT);
    tarihSatir->addWidget(new QLabel(QStringLiteral("→"), &dlg));
    tarihSatir->addWidget(bitT);
    tarihSatir->addStretch();

    auto* aktif = new QCheckBox(QStringLiteral("Aktif (panoda görünür)"), &dlg);
    aktif->setChecked(mevcut ? mevcut->aktif : true);
    auto* sira = new QSpinBox(&dlg);
    sira->setRange(0, 999);
    sira->setValue(mevcut ? mevcut->sira : 0);

    form->addRow(QStringLiteral("Başlık *"), baslik);
    form->addRow(QStringLiteral("Tip"), tip);
    form->addRow(QStringLiteral("İçerik"), icerik);
    form->addRow(QStringLiteral("Tarih"), sinirsiz);
    form->addRow(QString(), tarihSatir);
    form->addRow(QString(), aktif);
    form->addRow(QStringLiteral("Sıra"), sira);

    auto* butonlar =
        new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(butonlar);
    connect(butonlar, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(butonlar, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(sinirsiz, &QCheckBox::toggled, &dlg, [basT, bitT](bool v) {
        basT->setEnabled(!v);
        bitT->setEnabled(!v);
    });
    basT->setEnabled(!sinirsiz->isChecked());
    bitT->setEnabled(!sinirsiz->isChecked());

    if (dlg.exec() != QDialog::Accepted)
        return;
    if (baslik->text().trimmed().isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Pano"),
                             QStringLiteral("Başlık alanı zorunludur."));
        return;
    }

    QJsonObject satir;
    satir.insert(QLatin1String("baslik"), baslik->text().trimmed());
    satir.insert(QLatin1String("icerik"), icerik->toPlainText());
    satir.insert(QLatin1String("tip"), tip->currentText());
    satir.insert(QLatin1String("aktif"), aktif->isChecked());
    satir.insert(QLatin1String("sira"), sira->value());
    if (sinirsiz->isChecked()) {
        satir.insert(QLatin1String("baslangic"), QJsonValue(QJsonValue::Null));
        satir.insert(QLatin1String("bitis"), QJsonValue(QJsonValue::Null));
    } else {
        satir.insert(QLatin1String("baslangic"), tarihISO(basT->date()));
        satir.insert(QLatin1String("bitis"), tarihISO(bitT->date()));
    }
    if (!m_cfg->kurumKodu.isEmpty())
        satir.insert(QLatin1String("kurum_kodu"), m_cfg->kurumKodu);

    auto bitir = [this](bool ok, const QString& hata) {
        if (!ok)
            QMessageBox::warning(this, QStringLiteral("Pano"), hata);
        yenile();
    };
    if (mevcut)
        m_sb->patch(QStringLiteral("pano_duyuru?id=eq.") + urlKodla(mevcut->id),
                    QJsonDocument(satir),
                    [bitir](bool ok, const QJsonDocument&, const QString& e) { bitir(ok, e); });
    else
        m_sb->post(QStringLiteral("pano_duyuru"), QJsonDocument(satir),
                   [bitir](bool ok, const QJsonDocument&, const QString& e) { bitir(ok, e); });
}

void PanoSayfasi::sil()
{
    Duyuru d;
    if (!secili(d)) {
        QMessageBox::information(this, QStringLiteral("Pano"),
                                 QStringLiteral("Bir duyuru seçin."));
        return;
    }
    if (QMessageBox::question(this, QStringLiteral("Sil"),
                              QStringLiteral("\"%1\" silinsin mi?").arg(d.baslik))
        != QMessageBox::Yes)
        return;
    m_sb->del(QStringLiteral("pano_duyuru?id=eq.") + urlKodla(d.id),
              [this](bool ok, const QJsonDocument&, const QString& hata) {
                  if (!ok)
                      QMessageBox::warning(this, QStringLiteral("Pano"), hata);
                  yenile();
              });
}
