#include "SetupWizard.h"

#include "platform/Platform.h"
#include "supabase/SupabaseClient.h"
#include "ui/QrUtil.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QIcon>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMimeData>
#include <QPixmap>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>
#include <QDebug>

// ---------------------------------------------------------------- RolePage

RolePage::RolePage(QWidget* parent)
    : QWizardPage(parent)
{
    setTitle(QStringLiteral("Kurulum Türü Seçin"));
    setSubTitle(QStringLiteral("Bu bilgisayarda OptimusLock'u nasıl kullanacağınızı seçin."));

    auto* root = new QVBoxLayout(this);
    auto* row = new QHBoxLayout;
    row->setSpacing(16);

    auto makeCard = [this, row](const QString& title, const QString& desc) -> QRadioButton* {
        auto* card = new QFrame(this);
        card->setObjectName(QStringLiteral("RoleCard"));
        card->setFrameShape(QFrame::StyledPanel);
        auto* v = new QVBoxLayout(card);
        v->setContentsMargins(20, 20, 20, 20);
        auto* btn = new QRadioButton(title, card);
        btn->setObjectName(QStringLiteral("RoleRadio"));
        QFont f = btn->font();
        f.setPointSize(f.pointSize() + 3);
        f.setBold(true);
        btn->setFont(f);
        auto* d = new QLabel(desc, card);
        d->setObjectName(QStringLiteral("RoleDesc"));
        d->setWordWrap(true);
        v->addWidget(btn);
        v->addWidget(d, 1);
        row->addWidget(card, 1);
        return btn;
    };

    m_student = makeCard(
        QStringLiteral("Öğrenci"),
        QStringLiteral("Bu bilgisayar bir öğrenci tarafından kullanılır. Kurulumda KVKK aydınlatma "
                       "metni, gizlilik politikası ve kullanım koşulları onaylanır; bilgisayar "
                       "öğretmen tarafından izlenir, engellemeler uygulanır ve gerekirse ekranı "
                       "kilidlenir."));
    m_teacher = makeCard(
        QStringLiteral("Öğretmen"),
        QStringLiteral("Bu bilgisayar öğretmen yönetim panelidir. Aynı yasal adımlar "
                       "tamamlandıktan sonra sınıf bilgisayarlarını izleme, kilitleme, web ve "
                       "uygulama engelleme ile dosya paylaşma ekranı açılır."));

    root->addLayout(row);
    root->addStretch(1);

    connect(m_student, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked)
            m_teacher->setChecked(false);
        emit completeChanged();
    });
    connect(m_teacher, &QRadioButton::toggled, this, [this](bool checked) {
        if (checked)
            m_student->setChecked(false);
        emit completeChanged();
    });
}

bool RolePage::isComplete() const
{
    return m_student->isChecked() || m_teacher->isChecked();
}

bool RolePage::validatePage()
{
    if (!isComplete())
        return false;
    auto* wiz = qobject_cast<SetupWizard*>(wizard());
    if (wiz)
        wiz->setRole(m_student->isChecked() ? QStringLiteral("student")
                                            : QStringLiteral("teacher"));
    return true;
}

void RolePage::initializePage()
{
    auto* wiz = qobject_cast<SetupWizard*>(wizard());
    if (!wiz)
        return;
    if (wiz->role() == QLatin1String("teacher")) {
        m_teacher->setChecked(true);
    } else if (wiz->role() == QLatin1String("student")) {
        m_student->setChecked(true);
    }
}

// ---------------------------------------------------------------- LegalPage

namespace {
QString loadResourceText(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QStringLiteral("(Metin yüklenemedi: %1)").arg(path);
    return QString::fromUtf8(f.readAll());
}
} // namespace

LegalPage::LegalPage(QWidget* parent)
    : QWizardPage(parent)
{
    setTitle(QStringLiteral("Yasal Bilgilendirme ve Onaylar"));
    setSubTitle(QStringLiteral("Devam etmek için aşağıdaki üç metni okuyup onaylamanız gerekmektedir."));

    auto* root = new QVBoxLayout(this);

    auto* tabs = new QTabWidget(this);
    tabs->addTab([&] {
        auto* t = new QTextBrowser;
        t->setPlainText(loadResourceText(QStringLiteral(":/texts/kvkk.txt")));
        return t;
    }(), QStringLiteral("KVKK Aydınlatma Metni"));
    tabs->addTab([&] {
        auto* t = new QTextBrowser;
        t->setPlainText(loadResourceText(QStringLiteral(":/texts/privacy.txt")));
        return t;
    }(), QStringLiteral("Gizlilik Politikası"));
    tabs->addTab([&] {
        auto* t = new QTextBrowser;
        t->setPlainText(loadResourceText(QStringLiteral(":/texts/terms.txt")));
        return t;
    }(), QStringLiteral("Kullanım Koşulları"));
    root->addWidget(tabs, 1);

    m_acceptKvkk = new QCheckBox(QStringLiteral("KVKK Aydınlatma Metni'ni okudum ve onaylıyorum."), this);
    m_acceptPrivacy = new QCheckBox(QStringLiteral("Gizlilik Politikası'nı okudum ve onaylıyorum."), this);
    m_acceptTerms = new QCheckBox(QStringLiteral("Kullanım Koşulları'nı okudum ve onaylıyorum."), this);
    root->addWidget(m_acceptKvkk);
    root->addWidget(m_acceptPrivacy);
    root->addWidget(m_acceptTerms);
}

bool LegalPage::validatePage()
{
    if (!(m_acceptKvkk->isChecked() && m_acceptPrivacy->isChecked() && m_acceptTerms->isChecked())) {
        QMessageBox::warning(this, QStringLiteral("Onay Gerekli"),
                             QStringLiteral("Devam etmek için üç metnin de onay kutusunu "
                                            "işaretlemeniz gerekmektedir."));
        return false;
    }
    auto* wiz = qobject_cast<SetupWizard*>(wizard());
    if (wiz)
        wiz->setLegalAccepted();
    return true;
}

void LegalPage::initializePage()
{
    m_acceptKvkk->setChecked(false);
    m_acceptPrivacy->setChecked(false);
    m_acceptTerms->setChecked(false);
}

// ---------------------------------------------------------------- SupabasePage

SupabasePage::SupabasePage(QWidget* parent)
    : QWizardPage(parent)
{
    setTitle(QStringLiteral("Supabase Bağlantısı ve Kurum Bilgisi"));
    setSubTitle(QStringLiteral("Projenizin adresini, anon anahtarını ve kurum kodunu girin; "
                               "bağlantı başarılı olana kadar devam edilemez. "
                               "Web sitesinden aldığınız kurulum dosyasını buraya "
                               "sürükleyip bırakabilirsiniz."));

    auto* root = new QVBoxLayout(this);

    auto* form = new QFormLayout;
    m_url = new QLineEdit(this);
    m_url->setPlaceholderText(QStringLiteral("https://xxxxxxxx.supabase.co"));
    m_key = new QLineEdit(this);
    m_key->setEchoMode(QLineEdit::Password);
    m_key->setPlaceholderText(QStringLiteral("anon (public) anahtarı"));
    m_kurumKod = new QLineEdit(this);
    m_kurumKod->setPlaceholderText(QStringLiteral("örn. ATATURK-LISESI"));
    m_kurumKod->setMaxLength(32);
    m_kurumAd = new QLineEdit(this);
    m_kurumAd->setPlaceholderText(QStringLiteral("örn. Atatürk Anadolu Lisesi"));
    m_kurumAd->setMaxLength(120);
    form->addRow(QStringLiteral("Proje Adresi (URL):"), m_url);
    form->addRow(QStringLiteral("Anon Anahtar:"), m_key);
    form->addRow(QStringLiteral("Kurum Kodu:"), m_kurumKod);
    form->addRow(QStringLiteral("Kurum Adı:"), m_kurumAd);
    root->addLayout(form);

    // Web sitesinden indirilen kurulum dosyasını içe aktarma
    auto* fileRow = new QHBoxLayout;
    m_importBtn = new QPushButton(QStringLiteral("Kurulum Dosyasından Doldur..."), this);
    fileRow->addWidget(m_importBtn);
    auto* fileHint = new QLabel(QStringLiteral("veya .json dosyasını bu sayfaya sürükleyin"), this);
    fileHint->setObjectName(QStringLiteral("HintLabel"));
    fileRow->addWidget(fileHint, 1);
    root->addLayout(fileRow);
    setAcceptDrops(true);

    auto* hint = new QLabel(
        QStringLiteral("Supabase panelinde Project Settings → API bölümünden alınır. "
                       "Yalnızca \"anon public\" anahtarı girilmelidir; \"service_role\" anahtarı "
                       "paylaşılmamalıdır. Kurum kodu, web sitesindeki \"Kayıt Ol\" adımında "
                       "seçtiğiniz koddur — aynı kodu tüm sınıflarınızda kullanın."),
        this);
    hint->setObjectName(QStringLiteral("HintLabel"));
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto* row = new QHBoxLayout;
    m_testBtn = new QPushButton(QStringLiteral("Bağlantıyı Test Et"), this);
    m_status = new QLabel(this);
    row->addWidget(m_testBtn);
    row->addWidget(m_status, 1);
    root->addLayout(row);
    root->addStretch(1);

    connect(m_testBtn, &QPushButton::clicked, this, &SupabasePage::testConnection);
    connect(m_importBtn, &QPushButton::clicked, this, &SupabasePage::importFromFile);
    connect(m_url, &QLineEdit::textChanged, this, [this]() {
        m_testedOk = false;
        m_status->clear();
    });
    connect(m_key, &QLineEdit::textChanged, this, [this]() {
        m_testedOk = false;
        m_status->clear();
    });
}

void SupabasePage::initializePage()
{
    autoDetectFile();
}

void SupabasePage::autoDetectFile()
{
    // Uygulamanın yanında duran kurulum dosyası varsa otomatik doldur
    const QString side = QCoreApplication::applicationDirPath()
                         + QStringLiteral("/optimuslock-kurulum.json");
    if (QFile::exists(side))
        applyConfigFile(side);
}

bool SupabasePage::applyConfigFile(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject())
        return false;
    const QJsonObject o = doc.object();
    const QString url = o.value(QStringLiteral("supabaseUrl")).toString();
    const QString key = o.value(QStringLiteral("supabaseAnonKey")).toString();
    const QString kod = o.value(QStringLiteral("kurumKodu")).toString();
    const QString ad = o.value(QStringLiteral("kurumAdi")).toString();

    if (url.isEmpty() || key.isEmpty() || kod.isEmpty())
        return false;

    m_url->setText(url);
    m_key->setText(key);
    m_kurumKod->setText(kod);
    m_kurumAd->setText(ad);
    m_testedOk = false;
    m_status->setStyleSheet(QStringLiteral("color:#16a34a;"));
    m_status->setText(QStringLiteral("✓ Kurulum dosyası okundu: %1").arg(path));
    return true;
}

void SupabasePage::importFromFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Kurulum Dosyası Seçin"), QString(),
        QStringLiteral("OptimusLock kurulum dosyası (*.json);;Tüm dosyalar (*)"));
    if (path.isEmpty())
        return;
    if (!applyConfigFile(path)) {
        QMessageBox::warning(this, QStringLiteral("Dosya Hatası"),
                             QStringLiteral("Dosya okunamadı veya gerekli alanlar eksik:\n%1")
                                 .arg(path));
    }
}

void SupabasePage::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

void SupabasePage::dropEvent(QDropEvent* event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (urls.isEmpty())
        return;
    const QString path = urls.first().toLocalFile();
    if (path.isEmpty())
        return;
    if (!applyConfigFile(path)) {
        QMessageBox::warning(this, QStringLiteral("Dosya Hatası"),
                             QStringLiteral("Dosya okunamadı veya gerekli alanlar eksik:\n%1")
                                 .arg(path));
        return;
    }
    event->acceptProposedAction();
}

void SupabasePage::testConnection()
{
    const QString url = m_url->text().trimmed();
    const QString key = m_key->text().trimmed();
    if (!url.startsWith(QLatin1String("http://")) && !url.startsWith(QLatin1String("https://"))) {
        m_status->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_status->setText(QStringLiteral("✗ Geçerli bir http(s) adresi girin."));
        return;
    }
    if (key.isEmpty()) {
        m_status->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_status->setText(QStringLiteral("✗ Anahtar boş."));
        return;
    }

    m_testBtn->setEnabled(false);
    m_status->setStyleSheet(QStringLiteral("color:#2563eb;"));
    m_status->setText(QStringLiteral("Test ediliyor..."));
    QCoreApplication::processEvents();

    SupabaseClient client(url, key);
    QEventLoop loop;
    bool finished = false;
    bool ok = false;
    QString err;
    client.get(QStringLiteral("devices?select=id&limit=1"),
               [&](bool o, const QJsonDocument&, const QString& e) {
                   ok = o;
                   err = e;
                   finished = true;
                   if (loop.isRunning())
                       loop.quit();
               });
    if (!finished)
        loop.exec();

    m_testBtn->setEnabled(true);
    if (ok) {
        m_testedOk = true;
        m_testedUrl = url;
        m_testedKey = key;
        m_status->setStyleSheet(QStringLiteral("color:#16a34a;"));
        m_status->setText(QStringLiteral("✓ Bağlantı başarılı."));
    } else {
        m_testedOk = false;
        m_status->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_status->setText(QStringLiteral("✗ Başarısız: %1").arg(err));
    }
}

bool SupabasePage::validatePage()
{
    const QString url = m_url->text().trimmed();
    const QString key = m_key->text().trimmed();
    const QString kod = m_kurumKod->text().trimmed();
    const QString ad = m_kurumAd->text().trimmed();

    if (!url.startsWith(QLatin1String("http://")) && !url.startsWith(QLatin1String("https://"))) {
        QMessageBox::warning(this, QStringLiteral("Eksik Bilgi"),
                             QStringLiteral("Geçerli bir Supabase adresi girin."));
        return false;
    }
    if (key.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Eksik Bilgi"),
                             QStringLiteral("Supabase anon anahtarını girin."));
        return false;
    }
    if (!QRegularExpression(QStringLiteral("^[A-Za-z0-9_-]{3,32}$")).match(kod).hasMatch()) {
        QMessageBox::warning(
            this, QStringLiteral("Kurum Kodu"),
            QStringLiteral("Kurum kodu 3-32 karakter olmalı ve yalnızca harf, rakam, "
                           "tire ve alt çizgi içerebilir.\n\nÖrnek: ATATURK-LISESI"));
        return false;
    }
    if (ad.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Eksik Bilgi"),
                             QStringLiteral("Kurum (okul) adını girin."));
        return false;
    }
    if (!(m_testedOk && m_testedUrl == url && m_testedKey == key))
        testConnection();
    if (!m_testedOk) {
        QMessageBox::warning(this, QStringLiteral("Bağlantı Hatası"),
                             QStringLiteral("Supabase bağlantısı doğrulanamadı.\n\n%1")
                                 .arg(m_status->text()));
        return false;
    }

    auto* wiz = qobject_cast<SetupWizard*>(wizard());
    if (wiz) {
        wiz->setSupabase(url, key);
        wiz->setKurum(kod, ad);
    }
    return true;
}

// ---------------------------------------------------------------- NamePage

NamePage::NamePage(QWidget* parent)
    : QWizardPage(parent)
{
    setTitle(QStringLiteral("Cihaz Ekle"));
    setSubTitle(QStringLiteral(
        "Bu bilgisayarı eklemenin iki yolu var: telefonunuza kurduğunuz "
        "OptimusLock Mobil uygulamasıyla QR kodunu tarayın (cihaz adını "
        "telefondan girersiniz) ya da bilgisayar adını elle yazın."));

    auto* root = new QVBoxLayout(this);
    root->setSpacing(12);

    auto* radioRow = new QHBoxLayout;
    m_qrRadio = new QRadioButton(
        QStringLiteral("Uygulama ile Ekle  (QR kodunu tarayın)"), this);
    m_manualRadio = new QRadioButton(
        QStringLiteral("Elle Ekle  (bilgisayar adını buraya yazın)"), this);
    {
        QFont f = m_qrRadio->font();
        f.setPointSize(f.pointSize() + 1);
        f.setBold(true);
        m_qrRadio->setFont(f);
        m_manualRadio->setFont(f);
    }
    radioRow->addWidget(m_qrRadio);
    radioRow->addWidget(m_manualRadio);
    radioRow->addStretch(1);
    root->addLayout(radioRow);

    // --- QR paneli ---
    m_qrPanel = new QWidget(this);
    auto* qrRow = new QHBoxLayout(m_qrPanel);
    qrRow->setSpacing(20);

    m_qrImage = new QLabel(m_qrPanel);
    m_qrImage->setAlignment(Qt::AlignCenter);
    m_qrImage->setMinimumSize(250, 250);
    m_qrImage->setMaximumSize(280, 280);
    m_qrImage->setStyleSheet(QStringLiteral(
        "background:#ffffff; border:1px solid #d1d5db; border-radius:8px;"));

    auto* qrTextCol = new QVBoxLayout;
    m_qrStatus = new QLabel(m_qrPanel);
    m_qrStatus->setWordWrap(true);
    QFont sf = m_qrStatus->font();
    sf.setPointSize(sf.pointSize() + 1);
    m_qrStatus->setFont(sf);

    auto* qrHint = new QLabel(
        QStringLiteral("1. OptimusLock Mobil'i telefonunuza kurun.\n"
                       "2. Uygulamada “QR Tara” deyip bu kodu okutun.\n"
                       "3. Telefona cihaz adını yazıp kaydı tamamlayın.\n"
                       "4. Kayıt tamamlanınca İleri düğmesi açılacak."),
        m_qrPanel);
    qrHint->setObjectName(QStringLiteral("HintLabel"));
    qrHint->setWordWrap(true);

    qrTextCol->addWidget(m_qrStatus);
    qrTextCol->addWidget(qrHint);
    qrTextCol->addStretch(1);

    qrRow->addWidget(m_qrImage);
    qrRow->addLayout(qrTextCol, 1);
    root->addWidget(m_qrPanel);

    // --- Elle giriş paneli ---
    m_manualPanel = new QWidget(this);
    auto* manCol = new QVBoxLayout(m_manualPanel);
    manCol->setSpacing(8);
    manCol->addWidget(new QLabel(QStringLiteral("Bilgisayar adı:"), m_manualPanel));
    m_name = new QLineEdit(Platform::computerName(), m_manualPanel);
    m_name->setMaxLength(64);
    manCol->addWidget(m_name);
    auto* hint = new QLabel(
        QStringLiteral("Örnek: BT-04, Lab-PC-12, Ogretmen-Masa. Bu ad öğretmen "
                       "izleme ekranında listelenir."),
        m_manualPanel);
    hint->setObjectName(QStringLiteral("HintLabel"));
    hint->setWordWrap(true);
    manCol->addWidget(hint);
    manCol->addStretch(1);
    root->addWidget(m_manualPanel);
    root->addStretch(1);

    m_timer = new QTimer(this);
    m_timer->setInterval(2000);

    connect(m_timer, &QTimer::timeout, this, &NamePage::pollDevice);
    connect(m_qrRadio, &QRadioButton::toggled, this, [this](bool on) {
        if (on)
            setQrMode(true);
    });
    connect(m_manualRadio, &QRadioButton::toggled, this, [this](bool on) {
        if (on)
            setQrMode(false);
    });
    connect(m_name, &QLineEdit::textChanged, this,
            [this](const QString&) { emit completeChanged(); });

    m_qrRadio->setChecked(true);
}

void NamePage::resetEnrollment()
{
    m_timer->stop();
    m_deviceId.clear();
    m_registered = false;
    m_registeredName.clear();
    m_builtFor.clear();
    m_waitSec = 0;
}

void NamePage::setQrMode(bool qr)
{
    m_qrPanel->setVisible(qr);
    m_manualPanel->setVisible(!qr);
    m_waitSec = 0;
    if (qr && !m_registered && !m_deviceId.isEmpty())
        m_timer->start();
    else
        m_timer->stop();
    updateStatus();
    emit completeChanged();
}

void NamePage::updateStatus()
{
    if (m_registered) {
        m_qrStatus->setStyleSheet(QStringLiteral("color:#16a34a;"));
        m_qrStatus->setText(
            QStringLiteral("✓ Cihaz kaydedildi: %1\n\nİleri düğmesine basın.")
                .arg(m_registeredName));
    } else if (m_timer->isActive()) {
        m_qrStatus->setStyleSheet(QStringLiteral("color:#2563eb;"));
        m_qrStatus->setText(
            QStringLiteral("OptimusLock Mobil ile QR kodu tarayın...\n"
                           "Telefon bekleniyor (%1 sn)")
                .arg(m_waitSec));
    } else {
        m_qrStatus->setStyleSheet(QStringLiteral("color:#6b7280;"));
        m_qrStatus->setText(QStringLiteral("QR kod telefonla tarayılıyor..."));
    }
}

void NamePage::initializePage()
{
    auto* wiz = qobject_cast<SetupWizard*>(wizard());
    const AppConfig cfg = wiz ? wiz->resultConfig() : AppConfig();
    const bool cloud = cfg.hasCloudConfig();

    m_qrRadio->setEnabled(cloud);
    if (!cloud)
        m_manualRadio->setChecked(true);
    else if (!m_qrRadio->isChecked() && !m_manualRadio->isChecked())
        m_qrRadio->setChecked(true);

    if (cloud) {
        const QString fingerprint =
            cfg.normalizedUrl() + QLatin1Char('|') + cfg.supabaseAnonKey
            + QLatin1Char('|') + cfg.kurumKodu;
        if (!m_builtFor.isEmpty() && m_builtFor != fingerprint)
            resetEnrollment(); // bağlantı değişti → yeni kayıt beklemesi
        if (m_deviceId.isEmpty())
            m_deviceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        m_builtFor = fingerprint;

        const QString payload = QrUtil::enrollPayload(cfg, m_deviceId);
        const QImage img = QrUtil::render(payload, 640);
        m_qrImage->setPixmap(QPixmap::fromImage(img).scaled(
            248, 248, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }

    setQrMode(m_qrRadio->isChecked() && cloud);
}

void NamePage::cleanupPage()
{
    m_timer->stop();
}

void NamePage::pollDevice()
{
    auto* wiz = qobject_cast<SetupWizard*>(wizard());
    if (!wiz || m_registered || m_deviceId.isEmpty())
        return;
    const AppConfig cfg = wiz->resultConfig();
    if (!cfg.hasCloudConfig())
        return;

    m_waitSec += m_timer->interval() / 1000;
    SupabaseClient client(cfg.normalizedUrl(), cfg.supabaseAnonKey, this);
    client.get(QStringLiteral("devices?select=id,name&id=eq.") + m_deviceId,
               [this](bool ok, const QJsonDocument& doc, const QString&) {
                   if (!ok)
                       return;
                   const QJsonArray arr = doc.array();
                   if (arr.isEmpty()) {
                       updateStatus();
                       return;
                   }
                   m_registered = true;
                   m_registeredName =
                       arr.at(0).toObject().value(QStringLiteral("name")).toString();
                   m_name->setText(m_registeredName);
                   m_timer->stop();
                   updateStatus();
                   emit completeChanged();
               });
}

bool NamePage::isComplete() const
{
    if (m_qrRadio->isChecked() && m_qrRadio->isEnabled())
        return m_registered;
    return !m_name->text().trimmed().isEmpty();
}

bool NamePage::validatePage()
{
    auto* wiz = qobject_cast<SetupWizard*>(wizard());
    m_timer->stop();

    if (m_qrRadio->isChecked() && m_qrRadio->isEnabled()) {
        if (!m_registered || m_registeredName.isEmpty()) {
            QMessageBox::warning(
                this, QStringLiteral("Cihaz Ekle"),
                QStringLiteral("Cihaz henüz kaydedilmedi.\n\nTelefonla QR kodu "
                               "tarayıp cihaz adını girmesi bekleniyor."));
            return false;
        }
        if (wiz) {
            wiz->setComputerName(m_registeredName);
            wiz->setDeviceId(m_deviceId);
        }
        return true;
    }

    const QString name = m_name->text().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Eksik Bilgi"),
                             QStringLiteral("Bilgisayar adını yazın."));
        return false;
    }
    if (wiz)
        wiz->setComputerName(name);
    return true;
}

// ---------------------------------------------------------------- FinishPage

FinishPage::FinishPage(QWidget* parent)
    : QWizardPage(parent)
{
    setTitle(QStringLiteral("Kurulum Özeti"));
    setSubTitle(QStringLiteral("Bilgileri kontrol edin ve kurulumu tamamlayın."));

    auto* root = new QVBoxLayout(this);
    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("SummaryLabel"));
    m_summary->setWordWrap(true);
    m_summary->setTextFormat(Qt::RichText);
    root->addWidget(m_summary, 1);

    m_autoStart = new QCheckBox(QStringLiteral("Bilgisayar açılışında OptimusLock otomatik başlatılsın"), this);
    m_autoStart->setChecked(true);
    root->addWidget(m_autoStart);
}

bool FinishPage::autoStartChecked() const
{
    return m_autoStart->isChecked();
}

void FinishPage::initializePage()
{
    auto* wiz = qobject_cast<SetupWizard*>(wizard());
    if (!wiz)
        return;
    const AppConfig cfg = wiz->resultConfig();
    const bool teacher = cfg.role == QLatin1String("teacher");
    const QString legalTime = cfg.legalAcceptedAt.isEmpty()
                                  ? QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy hh:mm"))
                                  : cfg.legalAcceptedAt;

    // Öğrenci bilgisayarında açılışta başlatma zorunlu (önerilir, işaretli gelir)
    m_autoStart->setChecked(true);
    if (!teacher) {
        m_autoStart->setText(QStringLiteral(
            "Bilgisayar açılışında OptimusLock otomatik başlatılsın (önerilir)"));
    }

    QString next;
    if (teacher) {
        next = QStringLiteral(
            "<br><b>Kurulumdan sonra:</b> Masaüstüne <b>OptimusLock</b> kısayolu "
            "oluşturulur ve bilgisayar izleme ekranı açılır. Sınıftaki "
            "bilgisayarları izleyebilir, ekran kilitleyebilir, web/uygulama engelleyebilir "
            "ve dosya gönderebilirsiniz.");
    } else {
        next = QStringLiteral(
            "<br><b>Kurulumdan sonra:</b> Uygulama <b>penceresiz</b> (sadece görev "
            "çubuğu simgesiyle) arka planda çalışır; bilgisayar her açılışta otomatik "
            "başlatılır. Görev yöneticisi engeli varsayılan olarak <b>açık</b> gelir "
            "(öğretmen komutuyla değiştirilir).");
    }

    const QString guardText =
        teacher ? (cfg.taskGuard ? QStringLiteral("Açık") : QStringLiteral("Kapalı"))
                : QStringLiteral("Açık (varsayılan)");

    m_summary->setText(
        QStringLiteral("<table cellpadding='6'>"
                       "<tr><td><b>Rol</b></td><td>%1</td></tr>"
                       "<tr><td><b>Bilgisayar adı</b></td><td>%2</td></tr>"
                       "<tr><td><b>Supabase adresi</b></td><td>%3</td></tr>"
                       "<tr><td><b>Kurum</b></td><td>%7 (%8)</td></tr>"
                       "<tr><td><b>Yasal onay</b></td><td>Alındı — %4</td></tr>"
                       "<tr><td><b>Görev yöneticisi engeli</b></td><td>%5</td></tr>"
                       "</table>%6")
            .arg(teacher ? QStringLiteral("Öğretmen") : QStringLiteral("Öğrenci"),
                 cfg.computerName, cfg.normalizedUrl(), legalTime, guardText, next,
                 cfg.kurumAdi.isEmpty() ? QStringLiteral("—") : cfg.kurumAdi,
                 cfg.kurumKodu));
}

// ---------------------------------------------------------------- SetupWizard

SetupWizard::SetupWizard(QWidget* parent)
    : QWizard(parent)
{
    setWindowTitle(QStringLiteral("OptimusLock Kurulum Sihirbazı"));
    setWindowIcon(QIcon(QStringLiteral(":/icons/optimuslock.png")));
    setWizardStyle(QWizard::ClassicStyle);
    setOption(QWizard::NoDefaultButton, true);

    setPixmap(QWizard::LogoPixmap,
              QPixmap(QStringLiteral(":/icons/optimuslock.png"))
                  .scaled(72, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation));

    setPage(PageRole, new RolePage(this));
    setPage(PageLegal, new LegalPage(this));
    setPage(PageSupabase, new SupabasePage(this));
    setPage(PageName, new NamePage(this));
    setPage(PageFinish, new FinishPage(this));

    setStartId(PageRole);
    resize(860, 660);

    setButtonText(QWizard::BackButton, QStringLiteral("Geri"));
    setButtonText(QWizard::NextButton, QStringLiteral("İleri"));
    setButtonText(QWizard::FinishButton, QStringLiteral("Kurulumu Tamamla"));
    setButtonText(QWizard::CancelButton, QStringLiteral("İptal"));
}

void SetupWizard::setRole(const QString& role)
{
    m_cfg.role = role;
}

void SetupWizard::setSupabase(const QString& url, const QString& key)
{
    m_cfg.supabaseUrl = url;
    m_cfg.supabaseAnonKey = key;
}

void SetupWizard::setKurum(const QString& kod, const QString& ad)
{
    m_cfg.kurumKodu = kod;
    m_cfg.kurumAdi = ad;
}

void SetupWizard::setComputerName(const QString& name)
{
    m_cfg.computerName = name;
}

void SetupWizard::setDeviceId(const QString& id)
{
    m_cfg.deviceId = id;
}

void SetupWizard::setLegalAccepted()
{
    m_cfg.legalAccepted = true;
    m_cfg.legalAcceptedAt = QDateTime::currentDateTime().toString(Qt::ISODate);
}

void SetupWizard::accept()
{
    FinishPage* fp = qobject_cast<FinishPage*>(page(PageFinish));
    if (fp)
        m_cfg.autoStart = fp->autoStartChecked();

    if (m_cfg.legalAcceptedAt.isEmpty()) {
        m_cfg.legalAccepted = true;
        m_cfg.legalAcceptedAt = QDateTime::currentDateTime().toString(Qt::ISODate);
    }

    // Öğrenci bilgisayarında görev yöneticisi engeli varsayılan açık gelsin
    if (m_cfg.isStudent() && !m_cfg.taskGuard) {
        QString err;
        if (Platform::setTaskGuard(true, &err))
            m_cfg.taskGuard = true;
        else
            qWarning() << "Görev yöneticisi engeli açılamadı:" << err;
    }

    // Supabase'e cihaz kaydı (başarısızsa çevrimdışı devam seçilebilir).
    // QR ile telefondan kaydedilmişse (deviceId dolu) bu adım atlanır.
    if (m_cfg.deviceId.isEmpty()) {
        SupabaseClient client(m_cfg.normalizedUrl(), m_cfg.supabaseAnonKey);
        QJsonObject body;
        body.insert(QStringLiteral("name"), m_cfg.computerName);
        body.insert(QStringLiteral("role"), m_cfg.role);
        body.insert(QStringLiteral("os"), Platform::osDescription());
        body.insert(QStringLiteral("app_version"), QCoreApplication::applicationVersion());
        body.insert(QStringLiteral("ip"), Platform::localIp());
        body.insert(QStringLiteral("last_seen"), QStringLiteral("now"));
        if (!m_cfg.kurumKodu.isEmpty())
            body.insert(QStringLiteral("kurum_kodu"), m_cfg.kurumKodu);

        for (;;) {
            QEventLoop loop;
            bool finished = false;
            bool ok = false;
            QString err;
            QString id;
            client.post(QStringLiteral("devices"), QJsonDocument(body),
                        [&](bool o, const QJsonDocument& d, const QString& e) {
                            ok = o;
                            err = e;
                            if (o) {
                                const QJsonArray arr = d.array();
                                if (!arr.isEmpty())
                                    id = arr.at(0).toObject().value(QLatin1String("id")).toString();
                                else {
                                    ok = false;
                                    err = QStringLiteral("Sunucu boş yanıt döndürdü.");
                                }
                            }
                            finished = true;
                            if (loop.isRunning())
                                loop.quit();
                        });
            if (!finished)
                loop.exec();

            if (ok && !id.isEmpty()) {
                m_cfg.deviceId = id;
                break;
            }

            const auto btn = QMessageBox::warning(
                this, QStringLiteral("Cihaz Kaydı"),
                QStringLiteral("Cihaz kaydı tamamlanamadı:\n%1\n\n"
                               "Tekrar denemek ister misiniz? \"Vazgeç\" seçerseniz kurulum "
                               "çevrimdışı tamamlanır ve kayıt internet bağlantısı geldiğinde "
                               "otomatik yapılır.")
                    .arg(err),
                QMessageBox::Retry | QMessageBox::Abort, QMessageBox::Retry);
            if (btn != QMessageBox::Retry)
                break; // çevrimdışı devam
        }
    }

    m_cfg.setupDone = true;

    // Öğrenci bilgisayarında açılışta başlatma her zaman açık
    if (m_cfg.isStudent())
        m_cfg.autoStart = true;
    m_cfg.save();

    if (m_cfg.autoStart) {
        QString err;
        if (!Platform::setAutoStart(true, &err))
            qWarning() << "Otomatik başlatma ayarlanamadı:" << err;
    }

    // Öğretmen kurulumunda masaüstüne kısayol bırak
    if (m_cfg.isTeacher()) {
        QString err;
        if (!Platform::createDesktopShortcut(&err))
            qWarning() << "Masaüstü kısayolu oluşturulamadı:" << err;
    }

    QWizard::accept();
}
