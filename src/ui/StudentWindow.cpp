#include "StudentWindow.h"

#include "core/Agent.h"
#include "core/AppBlocker.h"
#include "core/FileShareService.h"
#include "core/LockController.h"
#include "core/TaskGuard.h"
#include "core/WebBlocker.h"
#include "ui/SettingsDialog.h"

#include <QApplication>
#include <QCloseEvent>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QSystemTrayIcon>
#include <QVBoxLayout>
#include <QDebug>

StudentWindow::StudentWindow(Agent* agent, QWidget* parent)
    : QWidget(parent)
    , m_agent(agent)
{
    setWindowTitle(QStringLiteral("OptimusLock — Durum"));
    setWindowIcon(QIcon(QStringLiteral(":/icons/optimuslock.png")));
    buildUi();
    buildTray();

    connect(m_agent, &Agent::notification, this,
            [this](const QString& title, const QString& msg) {
                if (m_tray)
                    m_tray->showMessage(title, msg, QSystemTrayIcon::Information, 4000);
                m_lblLastFile->setText(msg);
            });
    connect(m_agent, &Agent::cloudError, this, [this](const QString& err) {
        m_lastError = err;
        updateStatus();
    });
    connect(m_agent, &Agent::connectionChanged, this, [this](bool ok) {
        if (ok)
            m_lastError.clear();
        updateStatus();
    });
    connect(m_agent->lockController(), &LockController::lockChanged, this,
            [this](bool) { updateStatus(); });
    connect(m_agent->taskGuard(), &TaskGuard::changed, this, [this](bool) { updateStatus(); });
    connect(m_agent->webBlocker(), &WebBlocker::appliedChanged, this,
            [this](int, bool) { updateStatus(); });
    connect(m_agent->fileShares(), &FileShareService::fileReceived, this,
            [this](const QString& path) {
                m_lblLastFile->setText(path);
                if (m_tray)
                    m_tray->showMessage(QStringLiteral("Dosya alındı"), path,
                                        QSystemTrayIcon::Information, 5000);
            });
    connect(m_agent->fileShares(), &FileShareService::fileFailed, this,
            [this](const QString& err) {
                m_lblLastFile->setText(err);
                if (m_tray)
                    m_tray->showMessage(QStringLiteral("Dosya hatası"), err,
                                        QSystemTrayIcon::Warning, 5000);
            });

    m_timer.setInterval(3000);
    connect(&m_timer, &QTimer::timeout, this, &StudentWindow::updateStatus);
    m_timer.start();
    updateStatus();
}

void StudentWindow::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(10);

    auto* header = new QHBoxLayout;
    auto* logo = new QLabel(this);
    const QPixmap px(QStringLiteral(":/icons/optimuslock.png"));
    if (!px.isNull())
        logo->setPixmap(px.scaled(40, 40, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    auto* title = new QLabel(QStringLiteral("OptimusLock"), this);
    QFont tf = title->font();
    tf.setPointSize(tf.pointSize() + 4);
    tf.setBold(true);
    title->setFont(tf);
    auto* role = new QLabel(m_agent->config().isTeacher() ? QStringLiteral("Öğretmen")
                                                          : QStringLiteral("Öğrenci"),
                            this);
    role->setObjectName(QStringLiteral("SubtitleLabel"));
    header->addWidget(logo);
    header->addWidget(title);
    header->addWidget(role);
    header->addStretch(1);
    root->addLayout(header);

    auto* form = new QFormLayout;
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(8);

    auto* lblName = new QLabel(QStringLiteral("<b>%1</b>").arg(m_agent->config().computerName),
                               this);
    lblName->setTextFormat(Qt::RichText);
    m_lblConn = new QLabel(QStringLiteral("—"), this);
    m_lblWeb = new QLabel(QStringLiteral("—"), this);
    m_lblApp = new QLabel(QStringLiteral("—"), this);
    m_lblGuard = new QLabel(QStringLiteral("—"), this);
    m_lblLock = new QLabel(QStringLiteral("—"), this);
    m_lblLastFile = new QLabel(QStringLiteral("—"), this);
    m_lblLastFile->setWordWrap(true);
    m_lblLastFile->setMaximumWidth(380);

    form->addRow(QStringLiteral("Bilgisayar:"), lblName);
    form->addRow(QStringLiteral("Sunucu:"), new QLabel(m_agent->config().normalizedUrl(), this));
    form->addRow(QStringLiteral("Bağlantı:"), m_lblConn);
    form->addRow(QStringLiteral("Web engeli:"), m_lblWeb);
    form->addRow(QStringLiteral("Uygulama engeli:"), m_lblApp);
    form->addRow(QStringLiteral("Görev yöneticisi:"), m_lblGuard);
    form->addRow(QStringLiteral("Ekran kilidi:"), m_lblLock);
    form->addRow(QStringLiteral("Son olay:"), m_lblLastFile);
    root->addLayout(form);
    root->addStretch(1);

    auto* buttons = new QHBoxLayout;
    auto* refreshBtn = new QPushButton(QStringLiteral("Yenile"), this);
    auto* settingsBtn = new QPushButton(QStringLiteral("Ayarlar"), this);
    connect(refreshBtn, &QPushButton::clicked, this, &StudentWindow::updateStatus);
    connect(settingsBtn, &QPushButton::clicked, this, [this]() {
        SettingsDialog dlg(m_agent, this);
        dlg.exec();
    });
    // Öğrenci modunda çıkış arayüzü yoktur (tepsi menüsünde de kaldırıldı);
    // uygulama öğretmen tarafından yönetilir ve otomatik başlatılır.
    buttons->addWidget(refreshBtn);
    buttons->addWidget(settingsBtn);
    buttons->addStretch(1);
    root->addLayout(buttons);
}

void StudentWindow::buildTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable())
        return;

    m_tray = new QSystemTrayIcon(QIcon(QStringLiteral(":/icons/optimuslock.png")), this);
    m_tray->setToolTip(QStringLiteral("OptimusLock — %1").arg(m_agent->config().computerName));

    auto* menu = new QMenu(this);
    auto* showAction = menu->addAction(QStringLiteral("Durum penceresi"));
    connect(showAction, &QAction::triggered, this, &StudentWindow::toggleWindow);
    auto* settingsAction = menu->addAction(QStringLiteral("Ayarlar..."));
    connect(settingsAction, &QAction::triggered, this, [this]() {
        SettingsDialog dlg(m_agent, this);
        dlg.exec();
    });
    // Öğrenci modunda tepsi menüsünde "Çıkış" yoktur — uygulama
    // öğretmen tarafından yönetilir (taskGuard kapalıysa durum
    // penceresindeki Çıkış düğmesi kullanılabilir).
    m_tray->setContextMenu(menu);

    connect(m_tray, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::Trigger
                    || reason == QSystemTrayIcon::DoubleClick)
                    toggleWindow();
            });
    m_tray->show();
}

void StudentWindow::updateStatus()
{
    const AppConfig& cfg = m_agent->config();

    if (cfg.deviceId.isEmpty()) {
        m_lblConn->setText(QStringLiteral("Kayıt bekleniyor…"));
        m_lblConn->setStyleSheet(QStringLiteral("color:#d97706;"));
    } else if (!m_lastError.isEmpty()) {
        m_lblConn->setText(QStringLiteral("Hata: %1").arg(m_lastError));
        m_lblConn->setStyleSheet(QStringLiteral("color:#dc2626;"));
    } else {
        m_lblConn->setText(QStringLiteral("Çevrimiçi"));
        m_lblConn->setStyleSheet(QStringLiteral("color:#16a34a;"));
    }

    m_lblWeb->setText(QStringLiteral("%1 alan adı").arg(m_agent->webBlocker()->appliedCount())
                      + (m_agent->webBlocker()->lastApplyOk()
                             ? QString()
                             : QStringLiteral("  (uygulanamadı — yönetici yetkisi gerekebilir)")));
    m_lblApp->setText(QStringLiteral("%1 uygulama").arg(m_agent->appBlocker()->blockedCount()));
    m_lblGuard->setText(m_agent->taskGuard()->isEnabled() ? QStringLiteral("Açık")
                                                          : QStringLiteral("Kapalı"));
    m_lblGuard->setStyleSheet(m_agent->taskGuard()->isEnabled()
                                  ? QStringLiteral("color:#16a34a; font-weight:bold;")
                                  : QString());
    m_lblLock->setText(m_agent->lockController()->isLocked() ? QStringLiteral("Kilitli")
                                                             : QStringLiteral("Kilitli değil"));
    m_lblLock->setStyleSheet(m_agent->lockController()->isLocked()
                                 ? QStringLiteral("color:#dc2626; font-weight:bold;")
                                 : QString());
}

void StudentWindow::toggleWindow()
{
    if (isVisible() && isActiveWindow())
        hide();
    else {
        showNormal();
        raise();
        activateWindow();
    }
}

void StudentWindow::quitApp()
{
    if (m_agent->taskGuard()->isEnabled()) {
        QMessageBox::warning(
            this, QStringLiteral("Çıkış Engelli"),
            QStringLiteral("Görev yöneticisi koruması açık.\n\nBu bilgisayardan çıkış yapmak "
                           "için öğretmenin korumayı kapatması gerekir."));
        return;
    }
    m_exiting = true;
    if (m_tray)
        m_tray->hide();
    qApp->quit();
}

void StudentWindow::closeEvent(QCloseEvent* e)
{
    if (m_exiting) {
        e->accept();
        return;
    }
    e->ignore();
    if (m_tray) {
        hide();
        m_tray->showMessage(QStringLiteral("OptimusLock"),
                            QStringLiteral("Arka planda çalışmaya devam ediyor."),
                            QSystemTrayIcon::Information, 2500);
    } else {
        showMinimized(); // tepsi yoksa pencereyi küçült, süreç kalmaya devam etsin
    }
}
