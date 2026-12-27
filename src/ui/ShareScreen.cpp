#include "ShareScreen.h"

#include "platform/Platform.h"
#include "stream/ScreenReceiver.h"
#include "stream/ScreenStreamer.h"

#include <QCloseEvent>
#include <QEvent>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QPixmap>
#include <QResizeEvent>
#include <QScreen>
#include <QTimer>
#include <QVBoxLayout>
#include <QDebug>

ShareScreen::ShareScreen(const QString& host, const QString& teacherId, quint16 port,
                         QWidget* parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
    , m_host(host)
    , m_teacherId(teacherId)
    , m_port(port)
{
    setObjectName(QStringLiteral("ShareScreen"));
    setWindowTitle(QStringLiteral("OptimusLock - Ekran Paylaşımı"));
    setContextMenuPolicy(Qt::NoContextMenu);
    setStyleSheet(QStringLiteral("background:#000000;"));

    m_label = new QLabel(this);
    m_label->setAlignment(Qt::AlignCenter);
    m_label->setWordWrap(true);
    m_label->setStyleSheet(QStringLiteral(
        "QLabel{background:#000000;color:#94a3b8;font-size:22px;}"));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->addWidget(m_label, 1);

    showText(QStringLiteral("Öğretmen ekranı bağlanıyor… (%1:%2)").arg(m_host).arg(m_port));

    m_receiver = new ScreenReceiver(this);
    connect(m_receiver, &ScreenReceiver::connected, this, [this]() {
        qInfo() << "Ekran paylaşımı bağlandı:" << m_host;
    });
    connect(m_receiver, &ScreenReceiver::frameReceived, this, &ShareScreen::onFrame);
    connect(m_receiver, &ScreenReceiver::connectionFailed, this, &ShareScreen::onFailure);
    connect(m_receiver, &ScreenReceiver::disconnected, this, &ShareScreen::onDisconnected);

    m_retryTimer = new QTimer(this);
    m_retryTimer->setSingleShot(true);
    m_retryTimer->setInterval(2000);
    connect(m_retryTimer, &QTimer::timeout, this, &ShareScreen::tryConnect);

    m_keepAlive = new QTimer(this);
    m_keepAlive->setInterval(1500);
    connect(m_keepAlive, &QTimer::timeout, this, &ShareScreen::keepAlive);
}

ShareScreen::~ShareScreen()
{
    m_stopped = true;
    m_keepAlive->stop();
    m_retryTimer->stop();
    if (m_receiver)
        m_receiver->disconnectFromHost();

    // Klavye kilidini geri al
    Platform::setKeyBlocking(false);
    if (m_grabbed) {
        Platform::releaseKeyboard();
        m_grabbed = false;
    }
}

void ShareScreen::present()
{
    // Tüm ekranları kapsayacak şekilde genişlet (çoklu monitör)
    QRect g;
    const auto screens = QGuiApplication::screens();
    for (QScreen* s : screens)
        g = g.united(s->geometry());
    if (g.isEmpty() && QGuiApplication::primaryScreen())
        g = QGuiApplication::primaryScreen()->geometry();
    setGeometry(g);

    show();
    raise();
    activateWindow();

    // Windows: düşük seviyeli klavye kancası ile kısayolları yut
    // (Esc, Alt+F4, Alt+Tab, Win tuşları vb.)
    Platform::setKeyBlocking(true);

    // X11: tüm tuşları bu pencereye yakala (Wayland'da desteklenmez)
    QTimer::singleShot(150, this, [this]() {
        if (!isVisible() || m_stopped)
            return;
        QString err;
        if (Platform::grabKeyboard(static_cast<quintptr>(winId()), &err))
            m_grabbed = true;
        else
            qWarning() << "Klavye yakalanamadı:" << err;
    });

    if (!m_keepAlive->isActive())
        m_keepAlive->start();
    keepAlive();

    // İlk bağlantı denemesi
    if (m_currentFrame.isNull() && !m_retryTimer->isActive())
        tryConnect();
}

void ShareScreen::tryConnect()
{
    if (m_stopped)
        return;
    m_receiver->connectTo(m_host, m_teacherId, m_port);
}

void ShareScreen::onFrame(const QImage& image)
{
    if (m_stopped || image.isNull())
        return;
    m_currentFrame = image;
    m_hasFrame = true;
    render();
}

void ShareScreen::onFailure(const QString& reason)
{
    if (m_stopped)
        return;
    qWarning() << "Ekran paylaşımı bağlantı hatası:" << reason;
    if (!m_hasFrame)
        showText(QStringLiteral("Öğretmen ekranı bekleniyor… (%1:%2)").arg(m_host).arg(m_port));
    m_retryTimer->start();
}

void ShareScreen::onDisconnected()
{
    if (m_stopped)
        return;
    qWarning() << "Ekran paylaşımı bağlantısı koptu";
    if (!m_hasFrame)
        showText(QStringLiteral("Öğretmen ekranı bekleniyor… (%1:%2)").arg(m_host).arg(m_port));
    m_retryTimer->start();
}

void ShareScreen::render()
{
    if (m_currentFrame.isNull())
        return;
    const QPixmap px = QPixmap::fromImage(m_currentFrame);
    m_label->setPixmap(px.scaled(m_label->size(), Qt::KeepAspectRatio,
                                 Qt::SmoothTransformation));
}

void ShareScreen::showText(const QString& text)
{
    m_hasFrame = false;
    m_currentFrame = QImage();
    m_label->clear();
    m_label->setText(text);
}

void ShareScreen::keepAlive()
{
    if (!isVisible())
        return;
    raise();
    activateWindow();
}

void ShareScreen::closeEvent(QCloseEvent* e)
{
    // Paylaşım penceresi kapatılamaz; yalnızca öğretmenin stop komutuyla kapanır.
    e->ignore();
    if (isVisible())
        keepAlive();
}

void ShareScreen::keyPressEvent(QKeyEvent* e)
{
    // Tuşlar platform katmanında yutulur; burada da görmezden gel.
    e->ignore();
}

void ShareScreen::changeEvent(QEvent* e)
{
    if (e->type() == QEvent::ActivationChange && !isActiveWindow() && isVisible())
        QTimer::singleShot(0, this, [this]() {
            if (isVisible()) {
                raise();
                activateWindow();
            }
        });
    QWidget::changeEvent(e);
}

void ShareScreen::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    if (m_hasFrame)
        render();
}
