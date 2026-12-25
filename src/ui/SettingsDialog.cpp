#include "SettingsDialog.h"

#include "core/Agent.h"
#include "core/TaskGuard.h"
#include "platform/Platform.h"
#include "supabase/SupabaseClient.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProcess>
#include <QRandomGenerator>
#include <QPushButton>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

namespace {

constexpr auto kUninstallerName = "Uninstall OptimusLock.exe";
constexpr auto kEnrollFileName = "optimuslock-kurulum.json";
constexpr auto kPermitFileName = ".ol-uninstall";

QString loadResourceText(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QStringLiteral("(Metin yüklenemedi: %1)").arg(path);
    return QString::fromUtf8(f.readAll());
}

QTextBrowser* makeLegalBrowser(const QString& resource, QWidget* parent)
{
    auto* t = new QTextBrowser(parent);
    t->setPlainText(loadResourceText(resource));
    return t;
}

} // namespace

SettingsDialog::SettingsDialog(Agent* agent, QWidget* parent)
    : QDialog(parent)
    , m_agent(agent)
    , m_cfg(agent ? agent->config() : AppConfig::load())
{
    setWindowTitle(QStringLiteral("Ayarlar"));
    setWindowIcon(QIcon(QStringLiteral(":/icons/optimuslock.png")));
    resize(640, 520);

    auto* root = new QVBoxLayout(this);

    auto* tabs = new QTabWidget(this);
    tabs->addTab(buildGeneralTab(), QStringLiteral("Genel"));
    tabs->addTab(buildServerTab(), QStringLiteral("Sunucu"));
    tabs->addTab(buildStreamTab(), QStringLiteral("Ekran İzleme"));
    tabs->addTab(buildAboutTab(), QStringLiteral("Hakkında"));
    tabs->addTab(buildUninstallTab(), QStringLiteral("Kaldır"));
    root->addWidget(tabs, 1);

    auto* buttons = new QHBoxLayout;
    auto* saveBtn = new QPushButton(QStringLiteral("Kaydet"), this);
    auto* cancelBtn = new QPushButton(QStringLiteral("İptal"), this);
    saveBtn->setDefault(true);
    connect(saveBtn, &QPushButton::clicked, this, &SettingsDialog::accept);
    connect(cancelBtn, &QPushButton::clicked, this, &SettingsDialog::reject);
    buttons->addStretch(1);
    buttons->addWidget(saveBtn);
    buttons->addWidget(cancelBtn);
    root->addLayout(buttons);
}

QWidget* SettingsDialog::buildGeneralTab()
{
    auto* page = new QWidget(this);
    auto* root = new QVBoxLayout(page);

    auto* form = new QFormLayout;
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(10);

    auto* roleValue = new QLabel(m_cfg.isTeacher() ? QStringLiteral("Öğretmen")
                                                   : QStringLiteral("Öğrenci"),
                                 page);
    roleValue->setStyleSheet(QStringLiteral("font-weight:bold;"));
    form->addRow(QStringLiteral("Rol:"), roleValue);

    m_name = new QLineEdit(m_cfg.computerName, page);
    m_name->setMaxLength(64);
    form->addRow(QStringLiteral("Bilgisayar Adı:"), m_name);

    m_autoStart = new QCheckBox(QStringLiteral("Açılışta otomatik başlat"), page);
    m_autoStart->setChecked(m_cfg.autoStart);
    form->addRow(QString(), m_autoStart);

    m_taskGuard = new QCheckBox(
        QStringLiteral("Görev yöneticisi engelini bu bilgisayarda açık tut"), page);
    m_taskGuard->setChecked(m_cfg.taskGuard);
    form->addRow(QString(), m_taskGuard);

    root->addLayout(form);

    auto* hint = new QLabel(
        QStringLiteral("Bilgisayar adı ve sunucu bilgilerindeki değişikliklerin "
                       "uygulanması için uygulamanın yeniden başlatılması gerekir."),
        page);
    hint->setObjectName(QStringLiteral("HintLabel"));
    hint->setWordWrap(true);
    root->addWidget(hint);
    root->addStretch(1);
    return page;
}

QWidget* SettingsDialog::buildServerTab()
{
    auto* page = new QWidget(this);
    auto* root = new QVBoxLayout(page);

    auto* form = new QFormLayout;
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(10);

    m_url = new QLineEdit(m_cfg.supabaseUrl, page);
    m_url->setPlaceholderText(QStringLiteral("https://xxxxxxxx.supabase.co"));
    m_key = new QLineEdit(m_cfg.supabaseAnonKey, page);
    m_key->setEchoMode(QLineEdit::Password);
    m_key->setPlaceholderText(QStringLiteral("anon (public) anahtarı"));
    form->addRow(QStringLiteral("Proje Adresi (URL):"), m_url);
    form->addRow(QStringLiteral("Anon Anahtar:"), m_key);
    root->addLayout(form);

    auto* hint = new QLabel(
        QStringLiteral("Supabase panelinde Project Settings → API bölümünden alınır. "
                       "Yalnızca \"anon public\" anahtarı girilmelidir."),
        page);
    hint->setObjectName(QStringLiteral("HintLabel"));
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto* row = new QHBoxLayout;
    m_testBtn = new QPushButton(QStringLiteral("Bağlantıyı Test Et"), page);
    m_testStatus = new QLabel(page);
    row->addWidget(m_testBtn);
    row->addWidget(m_testStatus, 1);
    root->addLayout(row);

    connect(m_testBtn, &QPushButton::clicked, this, &SettingsDialog::testConnection);
    root->addStretch(1);
    return page;
}

QWidget* SettingsDialog::buildStreamTab()
{
    auto* page = new QWidget(this);
    auto* root = new QVBoxLayout(page);

    auto* form = new QFormLayout;
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(10);

    form->addRow(QStringLiteral("Yayın Portu:"),
                 new QLabel(QStringLiteral("5901 (TCP)"), page));
    form->addRow(QStringLiteral("Kare Hızı:"),
                 new QLabel(QStringLiteral("~4 fps"), page));
    form->addRow(QStringLiteral("Maks. Çözünürlük:"),
                 new QLabel(QStringLiteral("1280 px genişlik"), page));
    form->addRow(QStringLiteral("Biçim:"),
                 new QLabel(QStringLiteral("JPEG (kalite 60)"), page));
    root->addLayout(form);

    auto* hint = new QLabel(
        QStringLiteral("Canlı izleme, öğretmen bilgisayarının öğrenci bilgisayarına "
                       "5901 numaralı porttan bağlanmasını gerektirir. Güvenlik duvarında "
                       "bu porta gelen TCP bağlantısına izin verilmelidir."),
        page);
    hint->setObjectName(QStringLiteral("HintLabel"));
    hint->setWordWrap(true);
    root->addWidget(hint);
    root->addStretch(1);
    return page;
}

QWidget* SettingsDialog::buildAboutTab()
{
    auto* page = new QWidget(this);
    auto* root = new QVBoxLayout(page);

    auto* title = new QLabel(QStringLiteral("<b>OptimusLock 1.0.0</b>"), page);
    title->setTextFormat(Qt::RichText);
    root->addWidget(title);

    auto* sub = new QLabel(
        QStringLiteral("BT sınıfı bilgisayar izleme ve yönetim aracı."), page);
    sub->setObjectName(QStringLiteral("SubtitleLabel"));
    root->addWidget(sub);

    m_legalInfo = new QLabel(
        QStringLiteral("KVKK onay zamanı: %1")
            .arg(m_cfg.legalAcceptedAt.isEmpty()
                     ? QStringLiteral("—")
                     : m_cfg.legalAcceptedAt),
        page);
    m_legalInfo->setObjectName(QStringLiteral("HintLabel"));
    root->addWidget(m_legalInfo);

    auto* tabs = new QTabWidget(page);
    tabs->addTab(makeLegalBrowser(QStringLiteral(":/texts/kvkk.txt"), tabs),
                 QStringLiteral("KVKK Aydınlatma Metni"));
    tabs->addTab(makeLegalBrowser(QStringLiteral(":/texts/privacy.txt"), tabs),
                 QStringLiteral("Gizlilik Politikası"));
    tabs->addTab(makeLegalBrowser(QStringLiteral(":/texts/terms.txt"), tabs),
                 QStringLiteral("Kullanım Koşulları"));
    root->addWidget(tabs, 1);
    return page;
}

// ==========================================================================
// Kaldır — Windows kaldırma kilidinin uygulama tarafı
// ==========================================================================
QString SettingsDialog::defaultUninstallJsonPath() const
{
    return QCoreApplication::applicationDirPath() + QLatin1Char('/')
           + QString::fromLatin1(kEnrollFileName);
}

QString SettingsDialog::uninstallerPath() const
{
    return QCoreApplication::applicationDirPath() + QLatin1Char('/')
           + QString::fromLatin1(kUninstallerName);
}

QWidget* SettingsDialog::buildUninstallTab()
{
    auto* page = new QWidget(this);
    auto* root = new QVBoxLayout(page);

    auto* warn = new QLabel(
        QStringLiteral(
            "OptimusLock bu bilgisayardan <b>yalnızca bu bölümden</b> "
            "kaldırılabilir. Denetim Masası, kaldırma programının doğrudan "
            "çalıştırılması veya dosyaların elle silinmesi ile kaldırma "
            "<b>yapılamaz</b>."),
        page);
    warn->setWordWrap(true);
    warn->setTextFormat(Qt::RichText);
    warn->setStyleSheet(QStringLiteral("color:#b91c1c;"));
    root->addWidget(warn);

    auto* form = new QFormLayout;
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(10);

    auto* kodLbl = new QLabel(
        m_cfg.kurumKodu.isEmpty() ? QStringLiteral("—") : m_cfg.kurumKodu, page);
    kodLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto* adLbl = new QLabel(
        m_cfg.kurumAdi.isEmpty() ? QStringLiteral("—") : m_cfg.kurumAdi, page);
    adLbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addRow(QStringLiteral("Kurum Kodu:"), kodLbl);
    form->addRow(QStringLiteral("Kurum Adı:"), adLbl);

    auto* pathRow = new QHBoxLayout;
    m_uninstallPath = new QLineEdit(defaultUninstallJsonPath(), page);
    m_uninstallPath->setReadOnly(true);
    auto* browseBtn = new QPushButton(QStringLiteral("Değiştir…"), page);
    connect(browseBtn, &QPushButton::clicked, this,
            &SettingsDialog::chooseUninstallJson);
    pathRow->addWidget(m_uninstallPath, 1);
    pathRow->addWidget(browseBtn);
    form->addRow(QStringLiteral("Kurulum Dosyası:"), pathRow);
    root->addLayout(form);

    auto* expl = new QLabel(
        QStringLiteral(
            "Kaldırma işlemi, seçili <b>optimuslock-kurulum.json</b> dosyasındaki "
            "anahtarın (Supabase adresi, anon anahtar, kurum kodu ve kurum adı) bu "
            "bilgisayardaki kurulum ile <b>eşleşmesini</b> doğrular. Doğrulama "
            "başarısızsa kaldırma yapılamaz. Doğrulama sonrası tek kullanımlık bir "
            "izin belirteci üretilir ve kaldırma programı yalnızca bu belirteçle "
            "çalışır."),
        page);
    expl->setWordWrap(true);
    expl->setTextFormat(Qt::RichText);
    expl->setObjectName(QStringLiteral("HintLabel"));
    root->addWidget(expl);

    m_uninstallStatus = new QLabel(page);
    m_uninstallStatus->setWordWrap(true);
    root->addWidget(m_uninstallStatus);

    auto* btnRow = new QHBoxLayout;
    m_uninstallBtn = new QPushButton(QStringLiteral("OptimusLock'u Kaldır"), page);
    m_uninstallBtn->setStyleSheet(QStringLiteral(
        "background:#dc2626;color:#ffffff;font-weight:bold;padding:8px 20px;"));
    connect(m_uninstallBtn, &QPushButton::clicked, this,
            &SettingsDialog::uninstallApplication);
    btnRow->addStretch(1);
    btnRow->addWidget(m_uninstallBtn);
    root->addLayout(btnRow);
    root->addStretch(1);

    refreshUninstallState();
    return page;
}

void SettingsDialog::refreshUninstallState()
{
    if (!m_uninstallBtn)
        return;
    const bool hasUninstaller = QFile::exists(uninstallerPath());
    m_uninstallBtn->setEnabled(hasUninstaller);
    if (!hasUninstaller) {
        m_uninstallStatus->setStyleSheet(QStringLiteral("color:#6b7280;"));
        m_uninstallStatus->setText(
            QStringLiteral("Kaldırma programı bulunamadı — bu kopya kurulum "
                           "dışında çalıştırılıyor."));
    } else if (m_uninstallStatus->text().isEmpty()) {
        m_uninstallStatus->setStyleSheet(QStringLiteral("color:#6b7280;"));
        m_uninstallStatus->setText(
            QStringLiteral("Kaldırma programı: %1").arg(uninstallerPath()));
    }
}

void SettingsDialog::chooseUninstallJson()
{
    const QString start = m_uninstallPath->text().trimmed().isEmpty()
                              ? defaultUninstallJsonPath()
                              : m_uninstallPath->text().trimmed();
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Kurulum Dosyası Seçin"), start,
        QStringLiteral("OptimusLock kurulum dosyası (*.json);;Tüm dosyalar (*)"));
    if (path.isEmpty())
        return;
    m_uninstallPath->setText(path);

    QString err;
    if (validateUninstallJson(path, &err)) {
        m_uninstallStatus->setStyleSheet(QStringLiteral("color:#16a34a;"));
        m_uninstallStatus->setText(QStringLiteral("✓ Anahtar doğrulandı."));
    } else {
        m_uninstallStatus->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_uninstallStatus->setText(QStringLiteral("✗ %1").arg(err));
    }
}

bool SettingsDialog::validateUninstallJson(const QString& path, QString* error) const
{
    auto fail = [error](const QString& msg) {
        if (error)
            *error = msg;
        return false;
    };

    if (path.trimmed().isEmpty())
        return fail(QStringLiteral("Kurulum dosyası seçili değil."));

    QFile f(path.trimmed());
    if (!f.open(QIODevice::ReadOnly))
        return fail(QStringLiteral("Kurulum dosyası okunamadı:\n%1").arg(path));

    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject())
        return fail(QStringLiteral("Kurulum dosyası geçerli bir JSON değil."));

    const QJsonObject o = doc.object();
    const QString url = o.value(QStringLiteral("supabaseUrl")).toString().trimmed();
    const QString key = o.value(QStringLiteral("supabaseAnonKey")).toString().trimmed();
    const QString kod = o.value(QStringLiteral("kurumKodu")).toString().trimmed();
    const QString ad = o.value(QStringLiteral("kurumAdi")).toString().trimmed();

    if (url.isEmpty() || key.isEmpty() || kod.isEmpty())
        return fail(QStringLiteral("Kurulum dosyasında gerekli alanlar eksik "
                                  "(supabaseUrl / supabaseAnonKey / kurumKodu)."));

    // Kurulu yapılandımayla karşılaştır — anahtar bu bilgisayarla eşleşmeli.
    AppConfig cfg = m_cfg;
    if (cfg.supabaseUrl.trimmed().isEmpty() && cfg.supabaseAnonKey.trimmed().isEmpty())
        cfg = AppConfig::load();

    if (!cfg.supabaseUrl.trimmed().isEmpty()) {
        auto norm = [](QString u) {
            while (u.endsWith(QLatin1Char('/')))
                u.chop(1);
            return u;
        };
        if (norm(url) != norm(cfg.supabaseUrl))
            return fail(QStringLiteral("Supabase adresi bu kurulumla eşleşmiyor."));
    }
    if (!cfg.supabaseAnonKey.trimmed().isEmpty() && key != cfg.supabaseAnonKey.trimmed())
        return fail(QStringLiteral("Anon anahtar bu kurulumla eşleşmiyor."));
    if (!cfg.kurumKodu.trimmed().isEmpty() && kod != cfg.kurumKodu.trimmed())
        return fail(QStringLiteral("Kurum kodu bu kurulumla eşleşmiyor."));
    if (!cfg.kurumAdi.trimmed().isEmpty() && ad != cfg.kurumAdi.trimmed())
        return fail(QStringLiteral("Kurum adı bu kurulumla eşleşmiyor."));

    if (error)
        error->clear();
    return true;
}

void SettingsDialog::uninstallApplication()
{
    const QString jsonPath = m_uninstallPath->text().trimmed();
    QString err;
    if (!validateUninstallJson(jsonPath, &err)) {
        m_uninstallStatus->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_uninstallStatus->setText(QStringLiteral("✗ %1").arg(err));
        QMessageBox::warning(this, QStringLiteral("Doğrulama Başarısız"),
                             err + QStringLiteral("\n\nKaldırma yapılamaz."));
        return;
    }

    const QString uni = uninstallerPath();
    if (!QFile::exists(uni)) {
        QMessageBox::warning(this, QStringLiteral("Kaldırma Programı Yok"),
                             QStringLiteral("Kaldırma programı bulunamadı:\n%1").arg(uni));
        refreshUninstallState();
        return;
    }

    const auto ret = QMessageBox::question(
        this, QStringLiteral("OptimusLock'u Kaldır"),
        QStringLiteral(
            "OptimusLock bu bilgisayardan kaldırılacak.\n\n"
            "Kurulum dosyası anahtarı doğrulandı.\n\n"
            "Devam edilsin mi?"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes)
        return;

    // Tek kullanımlık rastgele izin belirteci üret ve yaz.
    static const char kHex[] = "0123456789abcdef";
    QString permit;
    permit.reserve(64);
    for (int i = 0; i < 64; ++i)
        permit += QLatin1Char(kHex[QRandomGenerator::global()->bounded(16)]);

    const QString permitPath =
        QCoreApplication::applicationDirPath() + QLatin1Char('/')
        + QString::fromLatin1(kPermitFileName);

    {
        QFile pf(permitPath);
        if (!pf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QMessageBox::warning(
                this, QStringLiteral("Kaldırma Reddedildi"),
                QStringLiteral(
                    "İzin dosyası oluşturulamadı, kaldırma yapılamaz.\n\n%1")
                    .arg(pf.errorString()));
            return;
        }
        pf.write(permit.toLatin1());
        pf.close();
    }

    // Kaldırma programını izin belirteciyle başlat. Belirteç eşleşmezse
    // kaldırma programı çalışmaz; bkz. installer\OptimusLock.nsi customUnInit.
    if (!QProcess::startDetached(uni,
                                 {QStringLiteral("--ol-permit=") + permit},
                                 QCoreApplication::applicationDirPath())) {
        QFile::remove(permitPath);
        QMessageBox::warning(this, QStringLiteral("Hata"),
                             QStringLiteral("Kaldırma programı başlatılamadı."));
        return;
    }

    // Uygulama dosyaları bırakılır; kaldırma programı devam eder.
    QCoreApplication::quit();
}

void SettingsDialog::testConnection()
{
    const QString url = m_url->text().trimmed();
    const QString key = m_key->text().trimmed();
    if (!url.startsWith(QLatin1String("http://"))
        && !url.startsWith(QLatin1String("https://"))) {
        m_testStatus->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_testStatus->setText(QStringLiteral("✗ Geçerli bir http(s) adresi girin."));
        return;
    }
    if (key.isEmpty()) {
        m_testStatus->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_testStatus->setText(QStringLiteral("✗ Anahtar boş."));
        return;
    }

    m_testBtn->setEnabled(false);
    m_testStatus->setStyleSheet(QStringLiteral("color:#2563eb;"));
    m_testStatus->setText(QStringLiteral("Test ediliyor..."));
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
        m_testStatus->setStyleSheet(QStringLiteral("color:#16a34a;"));
        m_testStatus->setText(QStringLiteral("✓ Bağlantı başarılı."));
    } else {
        m_testStatus->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_testStatus->setText(QStringLiteral("✗ Başarısız: %1").arg(err));
    }
}

bool SettingsDialog::validateServerFields()
{
    const QString url = m_url->text().trimmed();
    const QString key = m_key->text().trimmed();
    if (url != m_cfg.supabaseUrl.trimmed() || key != m_cfg.supabaseAnonKey.trimmed()) {
        if (!url.startsWith(QLatin1String("http://"))
            && !url.startsWith(QLatin1String("https://"))) {
            QMessageBox::warning(this, QStringLiteral("Eksik Bilgi"),
                                 QStringLiteral("Geçerli bir Supabase adresi girin."));
            return false;
        }
        if (key.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("Eksik Bilgi"),
                                 QStringLiteral("Supabase anon anahtarını girin."));
            return false;
        }
    }
    return true;
}

void SettingsDialog::accept()
{
    if (!validateServerFields())
        return;

    const QString newName = m_name->text().trimmed();
    if (newName.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Eksik Bilgi"),
                             QStringLiteral("Bilgisayar adını yazın."));
        return;
    }

    const bool serverChanged =
        m_url->text().trimmed() != m_cfg.supabaseUrl.trimmed()
        || m_key->text().trimmed() != m_cfg.supabaseAnonKey.trimmed();
    const bool nameChanged = newName != m_cfg.computerName;

    // Anında uygulanabilen ayarlar
    m_cfg.autoStart = m_autoStart->isChecked();
    QString err;
    if (!Platform::setAutoStart(m_cfg.autoStart, &err)) {
        QMessageBox::warning(this, QStringLiteral("Otomatik Başlatma"),
                             QStringLiteral("Ayar kaydedilemedi:\n%1").arg(err));
        return;
    }

    if (m_agent && m_agent->taskGuard()) {
        m_agent->taskGuard()->setEnabled(m_taskGuard->isChecked());
        // TaskGuard Agent'ın kopyasını kaydeder; bizim kopyamızı aynı değere eşitle
        // ki ardından yapacağımız save() geri yazma yapmasın.
        m_cfg.taskGuard = m_agent->taskGuard()->isEnabled();
    } else {
        m_cfg.taskGuard = m_taskGuard->isChecked();
    }

    m_cfg.computerName = newName;
    m_cfg.supabaseUrl = m_url->text().trimmed();
    m_cfg.supabaseAnonKey = m_key->text().trimmed();
    m_cfg.save();

    if (serverChanged || nameChanged) {
        const auto ret = QMessageBox::question(
            this, QStringLiteral("Yeniden Başlatma Gerekli"),
            QStringLiteral("Değişikliklerin uygulanması için uygulamanın yeniden "
                           "başlatılması gerekiyor.\n\nŞimdi yeniden başlatılsın mı?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (ret == QMessageBox::Yes)
            restartApplication();
    }

    QDialog::accept();
}

void SettingsDialog::restartApplication()
{
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {});
    QCoreApplication::quit();
}
