#include "LockScreen.h"

#include "platform/Platform.h"

#include <QCloseEvent>
#include <QDateTime>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPixmap>
#include <QScreen>
#include <QTimer>
#include <QVBoxLayout>
#include <QDebug>

LockScreen::LockScreen(const QString& computerName, QWidget* parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
    , m_computerName(computerName)
{
    setObjectName(QStringLiteral("LockScreen"));
    setWindowTitle(QStringLiteral("OptimusLock - Ekran Kilidi"));
    setContextMenuPolicy(Qt::NoContextMenu);
    setAttribute(Qt::WA_ShowWithoutActivating, false);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(48, 48, 48, 48);
    root->addStretch(1);

    auto* logo = new QLabel(this);
    QPixmap px(QStringLiteral(":/icons/optimuslock.png"));
    if (!px.isNull())
        logo->setPixmap(px.scaled(144, 144, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    logo->setAlignment(Qt::AlignCenter);
    root->addWidget(logo);

    auto* title = new QLabel(QStringLiteral("OptimusLock"), this);
    title->setObjectName(QStringLiteral("LockTitle"));
    title->setAlignment(Qt::AlignCenter);
    root->addWidget(title);

    auto* sub = new QLabel(m_computerName, this);
    sub->setObjectName(QStringLiteral("LockSub"));
    sub->setAlignment(Qt::AlignCenter);
    root->addWidget(sub);

    root->addSpacing(24);

    m_messageLabel = new QLabel(this);
    m_messageLabel->setObjectName(QStringLiteral("LockMessage"));
    m_messageLabel->setAlignment(Qt::AlignCenter);
    m_messageLabel->setWordWrap(true);
    root->addWidget(m_messageLabel);

    root->addSpacing(16);

    m_timeLabel = new QLabel(this);
    m_timeLabel->setObjectName(QStringLiteral("LockTime"));
    m_timeLabel->setAlignment(Qt::AlignCenter);
    root->addWidget(m_timeLabel);

    root->addSpacing(32);

    auto* hint = new QLabel(
        QStringLiteral("Bu ekran öğretmen komutuyla kaldırılır.\n"
                       "Kilit süresince kısayol tuşları, görev yöneticisi ve "
                       "sistem kapatma komutları devre dışıdır."),
        this);
    hint->setObjectName(QStringLiteral("LockHint"));
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    root->addWidget(hint);
    root->addStretch(2);

    m_keepAlive = new QTimer(this);
    m_keepAlive->setInterval(1500);
    connect(m_keepAlive, &QTimer::timeout, this, &LockScreen::keepAlive);
}

void LockScreen::keepAlive()
{
    if (!isVisible())
        return;
    raise();
    activateWindow();
    m_timeLabel->setText(QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy  hh:mm")));
}

void LockScreen::showLock(const QString& message)
{
    m_messageLabel->setText(message);
    m_timeLabel->setText(QDateTime::currentDateTime().toString(QStringLiteral("dd.MM.yyyy  hh:mm")));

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
    Platform::setKeyBlocking(true);

    // X11: tüm tuşları bu pencereye yakala (Wayland'da desteklenmez)
    QTimer::singleShot(150, this, [this]() {
        if (!isVisible())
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
}

void LockScreen::hideLock()
{
    m_keepAlive->stop();
    Platform::setKeyBlocking(false);
    if (m_grabbed) {
        Platform::releaseKeyboard();
        m_grabbed = false;
    }
    hide();
}

void LockScreen::reassert(const QString& message)
{
    m_messageLabel->setText(message);
    keepAlive();
}

void LockScreen::closeEvent(QCloseEvent* e)
{
    // Kilit ekranı kapatılamaz; sadece unlock() ile gizlenir.
    e->ignore();
    if (isVisible())
        keepAlive();
}

void LockScreen::keyPressEvent(QKeyEvent* e)
{
    // Tuşlar platform katmanında yutulur; burada da görmezden gel.
    e->ignore();
}

void LockScreen::changeEvent(QEvent* e)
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
