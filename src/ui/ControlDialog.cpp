#include "ControlDialog.h"

#include "core/Agent.h"
#include "platform/RemoteInput.h"
#include "stream/ScreenReceiver.h"
#include "stream/ScreenStreamer.h"

#include <QCheckBox>
#include <QCloseEvent>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QShowEvent>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>

namespace {
// Modifier tuşlarının "adı" (Qt) — bunlar tek başınamodsuz iletilir
bool isModifierName(const QString& n)
{
    return n == QLatin1String("Shift") || n == QLatin1String("Control")
           || n == QLatin1String("Alt") || n == QLatin1String("Meta")
           || n == QLatin1String("Super_L") || n == QLatin1String("Ctrl");
}
} // namespace

ControlDialog::ControlDialog(const Device& device, Agent* agent, QWidget* parent)
    : QDialog(parent)
    , m_device(device)
    , m_agent(agent)
{
    setWindowTitle(QStringLiteral("İzleme ve Kontrol — %1").arg(device.name));
    setWindowIcon(QIcon(QStringLiteral(":/icons/optimuslock.png")));
    setMinimumSize(720, 460);
    resize(1100, 700);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 8);
    root->setSpacing(6);

    // Üst satır: durum + istatistik + kontrol düğmesi + kilitleme
    auto* topRow = new QHBoxLayout;
    m_statusLabel = new QLabel(QStringLiteral("Bağlanıyor…"), this);
    m_statusLabel->setObjectName(QStringLiteral("SubtitleLabel"));
    m_statsLabel = new QLabel(this);
    m_statsLabel->setObjectName(QStringLiteral("SummaryLabel"));

    m_controlBtn = new QPushButton(QStringLiteral("Kontrolü Aç"), this);
    m_controlBtn->setCheckable(true);
    m_controlBtn->setEnabled(RemoteInput::available());
    if (!RemoteInput::available())
        m_controlBtn->setToolTip(QStringLiteral(
            "Bu ortamda uzaktan girdi desteklenmiyor (%1).").arg(RemoteInput::backend()));

    auto* lockBtn = new QPushButton(QStringLiteral("🔒 Kilitle"), this);
    auto* unlockBtn = new QPushButton(QStringLiteral("🔓 Kilidi Aç"), this);
    m_pauseBtn = new QPushButton(QStringLiteral("Duraklat"), this);
    auto* closeBtn = new QPushButton(QStringLiteral("Kapat"), this);

    connect(m_controlBtn, &QPushButton::toggled, this, &ControlDialog::toggleControl);
    connect(lockBtn, &QPushButton::clicked, this, [this]() { sendLock(true); });
    connect(unlockBtn, &QPushButton::clicked, this, [this]() { sendLock(false); });
    connect(m_pauseBtn, &QPushButton::clicked, this, [this]() {
        m_paused = !m_paused;
        m_pauseBtn->setText(m_paused ? QStringLiteral("Devam") : QStringLiteral("Duraklat"));
        if (!m_paused && !m_currentFrame.isNull())
            render();
    });
    connect(closeBtn, &QPushButton::clicked, this, &ControlDialog::close);

    topRow->addWidget(m_statusLabel, 1);
    topRow->addWidget(m_statsLabel);
    topRow->addWidget(m_controlBtn);
    topRow->addWidget(lockBtn);
    topRow->addWidget(unlockBtn);
    topRow->addWidget(m_pauseBtn);
    topRow->addWidget(closeBtn);
    root->addLayout(topRow);

    // Görüntü alanı — fare/klavye olayları buraya filtrelenir
    m_imageLabel = new QLabel(this);
    m_imageLabel->setAlignment(Qt::AlignCenter);
    m_imageLabel->setMinimumSize(480, 300);
    m_imageLabel->setFocusPolicy(Qt::StrongFocus);
    m_imageLabel->setMouseTracking(true);
    m_imageLabel->setText(QStringLiteral("Ekran bekleniyor…"));
    m_imageLabel->setStyleSheet(QStringLiteral(
        "background:#0f172a; border:1px solid #1e293b; border-radius:6px;"
        "color:#64748b; font-size:14px;"));
    m_imageLabel->installEventFilter(this);
    installEventFilter(this);
    root->addWidget(m_imageLabel, 1);

    // Alt satır: hızlı tuşlar + metin gönderme
    auto* bottomRow = new QHBoxLayout;
    m_hintLabel = new QLabel(QStringLiteral("Kontrol kapalı — yalnızca izleme."), this);
    m_hintLabel->setObjectName(QStringLiteral("SummaryLabel"));
    bottomRow->addWidget(m_hintLabel, 1);

    const QStringList quick = {QStringLiteral("Esc"), QStringLiteral("Tab"),
                               QStringLiteral("Return"), QStringLiteral("Backspace"),
                               QStringLiteral("Home"), QStringLiteral("End")};
    for (const QString& k : quick) {
        auto* b = new QPushButton(
            k == QLatin1String("Return")
                ? QStringLiteral("Enter")
                : (k == QLatin1String("Backspace") ? QStringLiteral("Sil") : k),
            this);
        b->setFocusPolicy(Qt::NoFocus);
        connect(b, &QPushButton::clicked, this, [this, k]() { sendQuickKey(k); });
        bottomRow->addWidget(b);
    }
    root->addLayout(bottomRow);

    auto* textRow = new QHBoxLayout;
    m_textEdit = new QLineEdit(this);
    m_textEdit->setPlaceholderText(
        QStringLiteral("Bilgisayara yazın ve Enter'a basın (Unicode destekli)…"));
    m_textEdit->setEnabled(false);
    m_sendTextBtn = new QPushButton(QStringLiteral("Gönder"), this);
    m_sendTextBtn->setEnabled(false);
    connect(m_textEdit, &QLineEdit::returnPressed, this, &ControlDialog::submitText);
    connect(m_sendTextBtn, &QPushButton::clicked, this, &ControlDialog::submitText);
    textRow->addWidget(m_textEdit, 1);
    textRow->addWidget(m_sendTextBtn);
    root->addLayout(textRow);

    m_receiver = new ScreenReceiver(this);
    connect(m_receiver, &ScreenReceiver::connected, this, &ControlDialog::onConnected);
    connect(m_receiver, &ScreenReceiver::frameReceived, this, &ControlDialog::onFrame);
    connect(m_receiver, &ScreenReceiver::connectionFailed, this, &ControlDialog::onFailure);
    connect(m_receiver, &ScreenReceiver::disconnected, this, &ControlDialog::onDisconnected);

    m_retryTimer = new QTimer(this);
    m_retryTimer->setSingleShot(true);
    m_retryTimer->setInterval(2000);
    connect(m_retryTimer, &QTimer::timeout, this, &ControlDialog::tryConnect);

    m_statsTimer = new QTimer(this);
    m_statsTimer->setInterval(1000);
    connect(m_statsTimer, &QTimer::timeout, this, [this]() {
        m_fpsShown = m_recentFrames;
        m_recentFrames = 0;
        if (m_connectedOnce) {
            m_statsLabel->setText(QStringLiteral("%1×%2 · %3 fps")
                                      .arg(m_nativeSize.width())
                                      .arg(m_nativeSize.height())
                                      .arg(m_fpsShown));
        }
    });
    m_statsTimer->start();
}

ControlDialog::~ControlDialog()
{
    if (m_receiver)
        m_receiver->disconnectFromHost();
}

void ControlDialog::showEvent(QShowEvent* e)
{
    QDialog::showEvent(e);
    if (!m_connectedOnce && m_retryCount == 0)
        tryConnect();
}

void ControlDialog::tryConnect()
{
    if (m_userClosed)
        return;
    if (m_device.ip.isEmpty()) {
        m_statusLabel->setText(QStringLiteral("IP adresi bilinmiyor — cihaz çevrimdışı olabilir."));
        return;
    }
    ++m_retryCount;
    m_statusLabel->setText(
        QStringLiteral("Bağlanıyor… (%1:%2)").arg(m_device.ip).arg(ScreenStreamer::kPort));
    m_receiver->connectTo(m_device.ip, m_device.id, ScreenStreamer::kPort);
}

void ControlDialog::onConnected()
{
    m_connectedOnce = true;
    m_retryCount = 0;
    m_statusLabel->setText(QStringLiteral("Bağlı — %1").arg(m_device.name));
    m_statusLabel->setStyleSheet(QStringLiteral("color:#16a34a; font-weight:bold;"));
}

void ControlDialog::onFrame(const QImage& image)
{
    if (m_paused)
        return;
    m_currentFrame = image;
    m_nativeSize = image.size();
    ++m_frameCount;
    ++m_recentFrames;
    render();
}

void ControlDialog::render()
{
    if (m_currentFrame.isNull())
        return;
    const QPixmap px = QPixmap::fromImage(m_currentFrame);
    m_imageLabel->setPixmap(px.scaled(m_imageLabel->size(), Qt::KeepAspectRatio,
                                      Qt::SmoothTransformation));
}

void ControlDialog::onFailure(const QString& reason)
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
        QMessageBox::warning(this, QStringLiteral("İzleme ve Kontrol"), m_statusLabel->text());
    }
}

void ControlDialog::onDisconnected()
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

bool ControlDialog::controlActive() const
{
    return m_controlOn && m_receiver && m_receiver->isConnected();
}

bool ControlDialog::sendInput(const QJsonObject& payload)
{
    if (!controlActive())
        return false;
    return m_receiver->sendInput(payload);
}

void ControlDialog::toggleControl(bool on)
{
    m_controlOn = on;
    if (on && !RemoteInput::available()) {
        m_controlBtn->setChecked(false);
        return;
    }
    m_controlBtn->setText(on ? QStringLiteral("Kontrol Kapalı") : QStringLiteral("Kontrolü Aç"));
    m_textEdit->setEnabled(on);
    m_sendTextBtn->setEnabled(on);
    m_imageLabel->setStyleSheet(
        on ? QStringLiteral("background:#0f172a; border:2px solid #16a34a; "
                           "border-radius:6px; color:#64748b; font-size:14px;")
           : QStringLiteral("background:#0f172a; border:1px solid #1e293b; "
                           "border-radius:6px; color:#64748b; font-size:14px;"));
    m_hintLabel->setText(
        on ? QStringLiteral("Kontrol AÇIK — fare tıklayabilir, yazabilirsiniz. "
                           "Arka uç: %1 · Odak için görüntüye tıklayın.")
                 .arg(RemoteInput::backend())
           : QStringLiteral("Kontrol kapalı — yalnızca izleme."));
    m_hintLabel->setStyleSheet(on ? QStringLiteral("color:#16a34a; font-weight:bold;")
                                  : QString());
    if (on)
        m_imageLabel->setFocus(Qt::OtherFocusReason);
}

void ControlDialog::sendLock(bool lock)
{
    if (!m_agent)
        return;
    QJsonObject payload;
    if (lock)
        payload.insert(QStringLiteral("message"),
                       QStringLiteral("Ekran öğretmen tarafından kilitlendi."));
    m_agent->sendCommand(m_device.id, lock ? QStringLiteral("lock") : QStringLiteral("unlock"),
                         payload, [this, lock](bool ok, const QJsonDocument&, const QString& err) {
                             m_statusLabel->setStyleSheet(
                                 ok ? QStringLiteral("color:#16a34a;")
                                    : QStringLiteral("color:#dc2626;"));
                             m_statusLabel->setText(
                                 ok ? (lock ? QStringLiteral("Kilit komutu gönderildi.")
                                            : QStringLiteral("Kaldırma komutu gönderildi."))
                                    : QStringLiteral("Komut gönderilemedi: %1").arg(err));
                         });
}

void ControlDialog::sendQuickKey(const QString& name)
{
    if (!controlActive())
        return;
    sendInput({{QStringLiteral("op"), QStringLiteral("key")},
               {QStringLiteral("k"), name},
               {QStringLiteral("d"), true}});
    sendInput({{QStringLiteral("op"), QStringLiteral("key")},
               {QStringLiteral("k"), name},
               {QStringLiteral("d"), false}});
    m_imageLabel->setFocus(Qt::OtherFocusReason);
}

void ControlDialog::submitText()
{
    const QString value = m_textEdit->text();
    if (value.isEmpty() || !controlActive())
        return;
    if (!sendInput({{QStringLiteral("op"), QStringLiteral("text")},
                    {QStringLiteral("s"), value}})) {
        m_hintLabel->setText(QStringLiteral("Metin gönderilemedi (bağlantı yok)."));
        return;
    }
    m_textEdit->clear();
    m_imageLabel->setFocus(Qt::OtherFocusReason);
}

// Fare/klavye olayları
bool ControlDialog::eventFilter(QObject* watched, QEvent* event)
{
    if (!controlActive())
        return QDialog::eventFilter(watched, event);

    const QEvent::Type t = event->type();

    if (watched == m_imageLabel) {
        if (t == QEvent::MouseMove) {
            if (!m_moveThrottle.isValid() || m_moveThrottle.elapsed() >= 25) {
                auto* me = static_cast<QMouseEvent*>(event);
                double nx = 0, ny = 0;
                if (mapToNative(me->pos(), nx, ny)) {
                    sendInput({{QStringLiteral("op"), QStringLiteral("move")},
                               {QStringLiteral("x"), nx},
                               {QStringLiteral("y"), ny}});
                    m_moveThrottle.restart();
                }
            }
            return true;
        }
        if (t == QEvent::MouseButtonPress || t == QEvent::MouseButtonRelease) {
            auto* me = static_cast<QMouseEvent*>(event);
            double nx = 0, ny = 0;
            if (!mapToNative(me->pos(), nx, ny))
                return true;
            const int b = (me->button() == Qt::RightButton)      ? 2
                          : (me->button() == Qt::MiddleButton)  ? 3
                                                                : 1;
            sendInput({{QStringLiteral("op"), QStringLiteral("button")},
                       {QStringLiteral("x"), nx},
                       {QStringLiteral("y"), ny},
                       {QStringLiteral("b"), b},
                       {QStringLiteral("d"), t == QEvent::MouseButtonPress}});
            return true;
        }
        if (t == QEvent::Wheel) {
            auto* we = static_cast<QWheelEvent*>(event);
            const int steps = we->angleDelta().y() > 0 ? 4 : 5;
            double nx = 0, ny = 0;
            mapToNative(we->position().toPoint(), nx, ny);
            sendInput({{QStringLiteral("op"), QStringLiteral("button")},
                       {QStringLiteral("x"), nx},
                       {QStringLiteral("y"), ny},
                       {QStringLiteral("b"), steps},
                       {QStringLiteral("d"), true}});
            return true;
        }
        if (t == QEvent::MouseButtonDblClick)
            return true; // çift tıklama tek tıklamaya dönüşmesin
    }

    if (t == QEvent::KeyPress || t == QEvent::KeyRelease) {
        auto* ke = static_cast<QKeyEvent*>(event);
        sendKeyEvent(ke, t == QEvent::KeyPress);
        return true; // öğrenci tarafında yazılsın, pencereye ulaşmasın
    }
    return QDialog::eventFilter(watched, event);
}

void ControlDialog::sendKeyEvent(QKeyEvent* e, bool down)
{
    if (!controlActive())
        return;
    const QString name = QKeySequence(e->key()).toString();
    if (name.isEmpty())
        return;

    // Modifier tuşları kendi başına (modsuz) gönderilir; basılı tuşa
    // uygulanacak modifier'lar RemoteInput içinde tuşun çevresinde basılır.
    quint32 mods = 0;
    if (!isModifierName(name))
        mods = quint32(e->modifiers());

    QString text;
    const QString txt = e->text();
    if (!txt.isEmpty() && txt.at(0).unicode() >= 32 && txt != QLatin1String(" "))
        text = txt;

    sendInput({{QStringLiteral("op"), QStringLiteral("key")},
               {QStringLiteral("k"), name},
               {QStringLiteral("t"), text},
               {QStringLiteral("m"), double(mods)},
               {QStringLiteral("d"), down}});
}

// Görüntü etiketindeki konum → ekran oranı (0..1)
bool ControlDialog::mapToNative(const QPoint& pos, double& nx, double& ny) const
{
    if (m_nativeSize.isEmpty())
        return false;
    QSize scaled = m_nativeSize;
    scaled.scale(m_imageLabel->size(), Qt::KeepAspectRatio);
    if (scaled.width() <= 0 || scaled.height() <= 0)
        return false;
    const int ox = (m_imageLabel->width() - scaled.width()) / 2;
    const int oy = (m_imageLabel->height() - scaled.height()) / 2;
    const double x = (pos.x() - ox) / double(scaled.width());
    const double y = (pos.y() - oy) / double(scaled.height());
    if (x < 0 || x > 1 || y < 0 || y > 1)
        return false;
    nx = x;
    ny = y;
    return true;
}

void ControlDialog::resizeEvent(QResizeEvent* e)
{
    QDialog::resizeEvent(e);
    render();
}

void ControlDialog::closeEvent(QCloseEvent* e)
{
    m_userClosed = true;
    m_retryTimer->stop();
    if (m_receiver)
        m_receiver->disconnectFromHost();
    QDialog::closeEvent(e);
}
