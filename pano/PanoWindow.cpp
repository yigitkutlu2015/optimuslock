#include "PanoWindow.h"

#include <QDate>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPointer>
#include <QTime>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "supabase/SupabaseClient.h"

namespace {
QString urlKodla(const QString& s)
{
    return QString::fromLatin1(QUrl::toPercentEncoding(s));
}

QString tarihISO(const QDate& d)
{
    return d.toString(Qt::ISODate);
}
} // namespace

PanoWindow::PanoWindow(QWidget* parent)
    : QWidget(parent)
{
    m_cfg = AppConfig::load();
    m_sb = new SupabaseClient(m_cfg.url, m_cfg.key, this);

    // Tam ekran, çerçevesiz, her zaman üstte
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setWindowState(Qt::WindowFullScreen);
    setStyleSheet(QStringLiteral("background-color:#0F172A;"));
    setFocusPolicy(Qt::StrongFocus);

    auto* ana = new QVBoxLayout(this);
    ana->setContentsMargins(48, 32, 48, 28);
    ana->setSpacing(14);

    // ---- Üst: okul adı, saat, tarih ----
    auto* ustSatir = new QHBoxLayout;
    m_okul = new QLabel(QStringLiteral("OPTIMUSLOCK"), this);
    m_okul->setStyleSheet(QStringLiteral(
        "color:#60A5FA; font-size:32px; font-weight:700; letter-spacing:4px;"));
    m_saat = new QLabel(this);
    m_saat->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_saat->setStyleSheet(QStringLiteral(
        "color:#F8FAFC; font-size:96px; font-weight:800;"));
    m_tarih = new QLabel(this);
    m_tarih->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_tarih->setStyleSheet(QStringLiteral(
        "color:#94A3B8; font-size:30px; font-weight:500;"));

    auto* saatKutu = new QVBoxLayout;
    saatKutu->setSpacing(0);
    saatKutu->addWidget(m_saat, 0, Qt::AlignRight);
    saatKutu->addWidget(m_tarih, 0, Qt::AlignRight);
    ustSatir->addWidget(m_okul, 0, Qt::AlignTop);
    ustSatir->addStretch();
    ustSatir->addLayout(saatKutu);
    ana->addLayout(ustSatir);

    // ---- Orta: dersler ----
    auto* dersKutu = new QVBoxLayout;
    dersKutu->setSpacing(8);
    m_aktifDers = new QLabel(QStringLiteral("—"), this);
    m_aktifDers->setObjectName(QStringLiteral("aktifDers"));
    m_aktifDers->setAlignment(Qt::AlignCenter);
    m_aktifDers->setStyleSheet(QStringLiteral(
        "QLabel#aktifDers { color:#94A3B8; font-size:72px; font-weight:800; }"));
    m_sonrakiDers = new QLabel(QStringLiteral("Sıradaki ders: —"), this);
    m_sonrakiDers->setAlignment(Qt::AlignCenter);
    m_sonrakiDers->setStyleSheet(QStringLiteral(
        "color:#38BDF8; font-size:40px; font-weight:600;"));
    dersKutu->addWidget(m_aktifDers);
    dersKutu->addWidget(m_sonrakiDers);
    dersKutu->addSpacing(20);
    ana->addLayout(dersKutu);

    // ---- Duyuru karuseli ----
    auto* duyuruKutu = new QVBoxLayout;
    duyuruKutu->setSpacing(10);
    m_duyuruTip = new QLabel(QStringLiteral("DUYURU"), this);
    m_duyuruTip->setAlignment(Qt::AlignCenter);
    m_duyuruTip->setStyleSheet(QStringLiteral(
        "QLabel { color:#FFFFFF; background:#334155; border-radius:14px; "
        "padding:8px 34px; font-size:30px; font-weight:800; letter-spacing:5px; }"));
    auto* tipSatir = new QHBoxLayout;
    tipSatir->addStretch();
    tipSatir->addWidget(m_duyuruTip);
    tipSatir->addStretch();
    m_duyuruBaslik = new QLabel(this);
    m_duyuruBaslik->setAlignment(Qt::AlignCenter);
    m_duyuruBaslik->setStyleSheet(QStringLiteral(
        "color:#FDE68A; font-size:56px; font-weight:800;"));
    m_duyuruIcerik = new QLabel(this);
    m_duyuruIcerik->setAlignment(Qt::AlignCenter);
    m_duyuruIcerik->setWordWrap(true);
    m_duyuruIcerik->setStyleSheet(QStringLiteral(
        "color:#E2E8F0; font-size:36px; font-weight:500;"));
    duyuruKutu->addLayout(tipSatir);
    duyuruKutu->addWidget(m_duyuruBaslik);
    duyuruKutu->addWidget(m_duyuruIcerik);
    duyuruKutu->addStretch(1);
    ana->addLayout(duyuruKutu, 1);

    // ---- Alt: yoklama + durum ----
    auto* altSatir = new QHBoxLayout;
    m_yoklama = new QLabel(QStringLiteral("Yoklama: —"), this);
    m_yoklama->setStyleSheet(QStringLiteral(
        "color:#A7F3D0; font-size:30px; font-weight:600;"));
    m_durum = new QLabel(this);
    m_durum->setStyleSheet(QStringLiteral("color:#64748B; font-size:22px;"));
    altSatir->addWidget(m_yoklama);
    altSatir->addStretch();
    altSatir->addWidget(m_durum);
    ana->addLayout(altSatir);

    // ---- Zamanlayıcılar ----
    m_saatZaman = new QTimer(this);
    connect(m_saatZaman, &QTimer::timeout, this, &PanoWindow::saatGuncelle);
    m_saatZaman->start(1000);

    m_karuselZaman = new QTimer(this);
    connect(m_karuselZaman, &QTimer::timeout, this, &PanoWindow::karuselAdimla);
    m_karuselZaman->start(10000);

    m_tazeZaman = new QTimer(this);
    connect(m_tazeZaman, &QTimer::timeout, this, &PanoWindow::yenile);
    m_tazeZaman->start(30000);

    saatGuncelle();
    karuselAdimla();

    // ---- İlk açılış: kurum kodu ----
    if (m_cfg.kurumKodu.isEmpty())
        ilkAyarKur();
    yenile();
}

void PanoWindow::keyPressEvent(QKeyEvent* ev)
{
    // Pano personeli uygulamayı sadece Ctrl+Q ile kapatır;
    // Esc ile yanlışlıkla kapatma olmasın.
    if (ev->key() == Qt::Key_Q && (ev->modifiers() & Qt::ControlModifier)) {
        close();
        return;
    }
    QWidget::keyPressEvent(ev);
}

void PanoWindow::ilkAyarKur()
{
    bool tamam = false;
    while (!tamam) {
        const QString kod = QInputDialog::getText(
            this, QStringLiteral("OptimusLock Pano"),
            QStringLiteral("Kurum kodunu girin (Yönetim programındaki kod):"),
            QLineEdit::Normal, QString(), &tamam)
            .trimmed();
        if (!tamam)
            continue; // iptal edilemez — kurum kodu olmadan pano çalışmaz
        if (kod.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("OptimusLock Pano"),
                                 QStringLiteral("Kurum kodu boş olamaz."));
            continue;
        }
        m_cfg.kurumKodu = kod;
        m_cfg.save();
        tamam = true;
    }
}

void PanoWindow::yenile()
{
    dersleriYukle();
    duyurulariYukle();
    yoklamayiYukle();
}

// ---------- Veri yükleme ----------

void PanoWindow::dersleriYukle()
{
    const int gun = QDate::currentDate().dayOfWeek(); // 1=Pazartesi … 7=Pazar
    QString yol = QStringLiteral(
        "ders_programi?select=gun,baslangic,bitis,ders_adi,ogretmen,sinif"
        "&gun=eq.%1&order=baslangic")
        .arg(gun);
    if (!m_cfg.kurumKodu.isEmpty())
        yol += QStringLiteral("&kurum_kodu=eq.") + urlKodla(m_cfg.kurumKodu);

    QPointer<PanoWindow> kalkan(this);
    m_sb->get(yol, [this, kalkan](bool ok, const QJsonDocument& doc, const QString& hata) {
        if (!kalkan)
            return;
        if (!ok) {
            m_durum->setText(QStringLiteral("Ders programı hatası: %1").arg(hata));
            return;
        }
        m_dersler.clear();
        for (const auto& v : doc.array()) {
            const auto o = v.toObject();
            Ders d;
            d.gun = o.value(QLatin1String("gun")).toInt();
            d.baslangic = o.value(QLatin1String("baslangic")).toString();
            d.bitis = o.value(QLatin1String("bitis")).toString();
            d.ad = o.value(QLatin1String("ders_adi")).toString();
            d.ogretmen = o.value(QLatin1String("ogretmen")).toString();
            d.sinif = o.value(QLatin1String("sinif")).toString();
            m_dersler.append(d);
        }
        saatGuncelle();
    });
}

void PanoWindow::duyurulariYukle()
{
    const QString bugun = tarihISO(QDate::currentDate());
    QString yol = QStringLiteral(
        "pano_duyuru?select=id,baslik,icerik,tip,baslangic,bitis,sira"
        "&aktif=eq.true&order=sira,created_at.desc");
    if (!m_cfg.kurumKodu.isEmpty())
        yol += QStringLiteral("&kurum_kodu=eq.") + urlKodla(m_cfg.kurumKodu);

    QPointer<PanoWindow> kalkan(this);
    m_sb->get(yol, [this, kalkan, bugun](bool ok, const QJsonDocument& doc, const QString& hata) {
        if (!kalkan)
            return;
        if (!ok) {
            m_durum->setText(QStringLiteral("Duyuru hatası: %1").arg(hata));
            return;
        }
        m_duyurular.clear();
        for (const auto& v : doc.array()) {
            const auto o = v.toObject();
            const QString bas = o.value(QLatin1String("baslangic")).toString();
            const QString bit = o.value(QLatin1String("bitis")).toString();
            // Tarih aralığı dışındakiler gösterilmez (boş = süresiz)
            if ((!bas.isEmpty() && bugun < bas) || (!bit.isEmpty() && bugun > bit))
                continue;
            Duyuru d;
            d.id = o.value(QLatin1String("id")).toString();
            d.baslik = o.value(QLatin1String("baslik")).toString();
            d.icerik = o.value(QLatin1String("icerik")).toString();
            d.tip = o.value(QLatin1String("tip")).toString();
            d.baslangic = bas;
            d.bitis = bit;
            d.sira = o.value(QLatin1String("sira")).toInt();
            m_duyurular.append(d);
        }
        m_karuselIndex = -1;
        karuselAdimla();
    });
}

void PanoWindow::yoklamayiYukle()
{
    const QString bugun = tarihISO(QDate::currentDate());
    QString yol = QStringLiteral("yoklama?select=durum&tarih=eq.") + bugun;
    if (!m_cfg.kurumKodu.isEmpty())
        yol += QStringLiteral("&kurum_kodu=eq.") + urlKodla(m_cfg.kurumKodu);

    QPointer<PanoWindow> kalkan(this);
    m_sb->get(yol, [this, kalkan](bool ok, const QJsonDocument& doc, const QString&) {
        if (!kalkan || !ok)
            return; // yoklama pano için kritik değil; sessizce atla
        int var = 0, yok = 0, gec = 0, izinli = 0;
        for (const auto& v : doc.array()) {
            const QString d = v.toObject().value(QLatin1String("durum")).toString();
            if (d == QLatin1String("var"))
                ++var;
            else if (d == QLatin1String("yok"))
                ++yok;
            else if (d == QLatin1String("gec"))
                ++gec;
            else if (d == QLatin1String("izinli"))
                ++izinli;
        }
        m_var = var;
        m_yok = yok;
        QString metin = QStringLiteral("Yoklama: %1 var").arg(var);
        if (yok > 0)
            metin += QStringLiteral(" · %1 yok").arg(yok);
        if (gec > 0)
            metin += QStringLiteral(" · %1 geç").arg(gec);
        if (izinli > 0)
            metin += QStringLiteral(" · %1 izinli").arg(izinli);
        m_yoklama->setText(metin);
    });
}

// ---------- Karusel ----------

void PanoWindow::karuselAdimla()
{
    if (m_duyurular.isEmpty()) {
        m_duyuruTip->setText(QStringLiteral("DUYURU"));
        m_duyuruTip->setStyleSheet(QStringLiteral(
            "QLabel { color:#FFFFFF; background:#334155; border-radius:14px; "
            "padding:8px 34px; font-size:30px; font-weight:800; letter-spacing:5px; }"));
        m_duyuruBaslik->setText(QStringLiteral("OptimusLock Dijital Pano"));
        m_duyuruIcerik->setText(
            QStringLiteral("Yeni duyurular Yönetim programından yayınlanır."));
        return;
    }

    m_karuselIndex = (m_karuselIndex + 1) % m_duyurular.size();
    const Duyuru& d = m_duyurular.at(m_karuselIndex);

    QString tipAdi, tipRenk;
    if (d.tip == QLatin1String("acil")) {
        tipAdi = QStringLiteral("ACİL");
        tipRenk = QStringLiteral("#DC2626");
    } else if (d.tip == QLatin1String("etkinlik")) {
        tipAdi = QStringLiteral("ETKİNLİK");
        tipRenk = QStringLiteral("#2563EB");
    } else if (d.tip == QLatin1String("yemek")) {
        tipAdi = QStringLiteral("YEMEK");
        tipRenk = QStringLiteral("#F59E0B");
    } else if (d.tip == QLatin1String("ders")) {
        tipAdi = QStringLiteral("DERS");
        tipRenk = QStringLiteral("#059669");
    } else {
        tipAdi = QStringLiteral("DUYURU");
        tipRenk = QStringLiteral("#334155");
    }

    m_duyuruTip->setText(tipAdi);
    m_duyuruTip->setStyleSheet(QStringLiteral(
        "QLabel { color:#FFFFFF; background:%1; border-radius:14px; "
        "padding:8px 34px; font-size:30px; font-weight:800; letter-spacing:5px; }")
        .arg(tipRenk));
    m_duyuruBaslik->setText(d.baslik);
    m_duyuruIcerik->setText(d.icerik);
}

// ---------- Saat / ders vurgusu ----------

int PanoWindow::aktifDersIndex() const
{
    const QString simdiStr = QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
    for (int i = 0; i < m_dersler.size(); ++i) {
        const Ders& d = m_dersler.at(i);
        if (d.baslangic <= simdiStr && simdiStr < d.bitis)
            return i;
    }
    return -1;
}

void PanoWindow::saatGuncelle()
{
    m_saat->setText(QTime::currentTime().toString(QStringLiteral("HH:mm")));
    m_tarih->setText(QLocale::system().toString(QDate::currentDate(), QLocale::LongFormat));

    const int aktif = aktifDersIndex();
    if (aktif >= 0) {
        const Ders& d = m_dersler.at(aktif);
        m_aktifDers->setText(QStringLiteral("▶ %1  —  %2")
                                 .arg(d.ad, d.baslangic.left(5) + QLatin1Char('-')
                                               + d.bitis.left(5)));
        m_aktifDers->setStyleSheet(QStringLiteral(
            "QLabel#aktifDers { color:#4ADE80; font-size:72px; font-weight:800; }"));
        if (aktif + 1 < m_dersler.size()) {
            const Ders& s = m_dersler.at(aktif + 1);
            m_sonrakiDers->setText(QStringLiteral("Sıradaki: %1  (%2-%3)")
                                       .arg(s.ad, s.baslangic.left(5), s.bitis.left(5)));
        } else {
            m_sonrakiDers->setText(QStringLiteral("Bugünün son dersi"));
        }
    } else {
        m_aktifDers->setText(QStringLiteral("⏱ Ders dışı"));
        m_aktifDers->setStyleSheet(QStringLiteral(
            "QLabel#aktifDers { color:#94A3B8; font-size:72px; font-weight:800; }"));
        const QString simdiStr = QTime::currentTime().toString(QStringLiteral("HH:mm:ss"));
        QString metin = QStringLiteral("Sıradaki ders: —");
        for (const Ders& d : m_dersler) {
            if (simdiStr < d.baslangic) {
                metin = QStringLiteral("Sıradaki: %1  (%2-%3)")
                            .arg(d.ad, d.baslangic.left(5), d.bitis.left(5));
                break;
            }
        }
        m_sonrakiDers->setText(metin);
    }
}
