#include "ScreenViewerDialog.h"

#include "core/Agent.h"
#include "stream/ScreenReceiver.h"
#include "stream/ScreenStreamer.h"

#include <QCloseEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QShowEvent>
#include <QTimer>
#include <QVBoxLayout>

ScreenViewerDialog::ScreenViewerDialog(const Device& device, Agent* agent, QWidget* parent)
    : QDialog(parent)
    , m_device(device)
    , m_agent(agent)
{
    setWindowTitle(QStringLiteral("Canlı İzleme — %1").arg(device.name));
    setWindowIcon(QIcon(QStringLiteral(":/icons/optimuslock.png")));
    setMinimumSize(640, 420);
    resize(1024, 640);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(6);

    // Üst bilgi satırı
    auto* topRow = new QHBoxLayout;
    m_statusLabel = new QLabel(QStringLiteral("Bağlanıyor…"), this);
    m_statusLabel->setObjectName(QStringLiteral("SubtitleLabel"));
    m_statsLabel = new QLabel(this);
    m_statsLabel->setObjectName(QStringLiteral("SummaryLabel"));
    m_pauseBtn = new QPushButton(QStringLiteral("Duraklat"), this);
    auto* closeBtn = new QPushButton(QStringLiteral("Kapat"), this);
    connect(m_pauseBtn, &QPushButton::clicked, this, &ScreenViewerDialog::togglePause);
    connect(closeBtn, &QPushButton::clicked, this, &ScreenViewerDialog::close);
    topRow->addWidget(m_statusLabel, 1);
    topRow->addWidget(m_statsLabel);
    topRow->addWidget(m_pauseBtn);
    topRow->addWidget(closeBtn);
    root->addLayout(topRow);

    // Görüntü alanı
    m_imageLabel = new QLabel(this);
    m_imageLabel->setAlignment(Qt::AlignCenter);
    m_imageLabel->setMinimumSize(480, 300);
    m_imageLabel->setStyleSheet(
        QStringLiteral("background:#0f172a; border:1px solid #1e293b; border-radius:6px;"));
    m_imageLabel->setText(QStringLiteral("Ekran bekleniyor…"));
    m_imageLabel->setStyleSheet(m_imageLabel->styleSheet()
                                + QStringLiteral("color:#64748b; font-size:14px;"));
    root->addWidget(m_imageLabel, 1);

    m_receiver = new ScreenReceiver(this);
    connect(m_receiver, &ScreenReceiver::connected, this, &ScreenViewerDialog::onConnected);
    connect(m_receiver, &ScreenReceiver::frameReceived, this, &ScreenViewerDialog::onFrame);
    connect(m_receiver, &ScreenReceiver::connectionFailed, this,
            &ScreenViewerDialog::onFailure);
    connect(m_receiver, &ScreenReceiver::disconnected, this,
            &ScreenViewerDialog::onDisconnected);

    m_retryTimer = new QTimer(this);
    m_retryTimer->setSingleShot(true);
    m_retryTimer->setInterval(2000);
    connect(m_retryTimer, &QTimer::timeout, this, &ScreenViewerDialog::tryConnect);

    m_statsTimer = new QTimer(this);
    m_statsTimer->setInterval(1000);
    connect(m_statsTimer, &QTimer::timeout, this, [this]() {
        m_fpsShown = m_recentFrames;
        m_recentFrames = 0;
        if (m_connectedOnce) {
            const QString stats = QStringLiteral("%1×%2 · %3 fps")
                                      .arg(m_nativeSize.width())
                                      .arg(m_nativeSize.height())
                                      .arg(m_fpsShown);
            m_statsLabel->setText(stats);
        }
    });
    m_statsTimer->start();
}

ScreenViewerDialog::~ScreenViewerDialog()
{
    if (m_receiver)
        m_receiver->disconnectFromHost();
}

void ScreenViewerDialog::showEvent(QShowEvent* e)
{
    QDialog::showEvent(e);
    if (!m_connectedOnce && m_retryCount == 0)
        tryConnect();
}

void ScreenViewerDialog::tryConnect()
{
    if (m_userClosed)
        return;
    if (m_device.ip.isEmpty()) {
        m_statusLabel->setText(
            QStringLiteral("IP adresi bilinmiyor — cihaz çevrimdışı olabilir."));
        return;
    }
    ++m_retryCount;
    m_statusLabel->setText(
        QStringLiteral("Bağlanıyor… (%1:%2)").arg(m_device.ip).arg(ScreenStreamer::kPort));
    m_receiver->connectTo(m_device.ip, m_device.id, ScreenStreamer::kPort);
}

void ScreenViewerDialog::onConnected()
{
    m_connectedOnce = true;
    m_retryCount = 0;
    m_statusLabel->setText(QStringLiteral("Bağlı — %1").arg(m_device.name));
    m_statusLabel->setStyleSheet(QStringLiteral("color:#16a34a; font-weight:bold;"));
}

void ScreenViewerDialog::onFrame(const QImage& image)
{
    if (m_paused)
        return;
    m_currentFrame = image;
    m_nativeSize = image.size();
    ++m_frameCount;
    ++m_recentFrames;
    render();
}

void ScreenViewerDialog::render()
{
    if (m_currentFrame.isNull())
        return;
    const QPixmap px = QPixmap::fromImage(m_currentFrame);
    m_imageLabel->setPixmap(px.scaled(m_imageLabel->size(), Qt::KeepAspectRatio,
                                      Qt::SmoothTransformation));
}

void ScreenViewerDialog::onFailure(const QString& reason)
{
    m_statusLabel->setStyleSheet(QStringLiteral("color:#dc2626;"));
    if (m_retryCount < 5) {
        m_statusLabel->setText(
            QStringLiteral("Bağlantı kurulamadı (%1) — yeniden deneniyor…").arg(reason));
        m_retryTimer->start();
    } else {
        m_statusLabel->setText(
            QStringLiteral("Bağlantı kurulamadı: %1\n"
                           "Öğrenci bilgisayarının çevrimiçi olduğundan ve güvenlik "
                           "duvarının %2 portuna izin verdiğinden emin olun.")
                .arg(reason)
                .arg(ScreenStreamer::kPort));
        QMessageBox::warning(this, QStringLiteral("Canlı İzleme"),
                             m_statusLabel->text());
    }
}

void ScreenViewerDialog::onDisconnected()
{
    if (m_userClosed)
        return;
    if (m_connectedOnce && m_retryCount < 10) {
        m_statusLabel->setStyleSheet(QStringLiteral("color:#d97706;"));
        m_statusLabel->setText(QStringLiteral("Bağlantı koptu — yeniden bağlanılıyor…"));
        m_retryTimer->start();
    } else if (!m_connectedOnce) {
        m_statusLabel->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_statusLabel->setText(QStringLiteral("Bağlantı kurulamadı."));
    }
}

void ScreenViewerDialog::togglePause()
{
    m_paused = !m_paused;
    m_pauseBtn->setText(m_paused ? QStringLiteral("Devam") : QStringLiteral("Duraklat"));
    if (!m_paused && !m_currentFrame.isNull())
        render();
}

void ScreenViewerDialog::resizeEvent(QResizeEvent* e)
{
    QDialog::resizeEvent(e);
    render();
}

void ScreenViewerDialog::closeEvent(QCloseEvent* e)
{
    m_userClosed = true;
    m_retryTimer->stop();
    if (m_receiver)
        m_receiver->disconnectFromHost();
    QDialog::closeEvent(e);
}
