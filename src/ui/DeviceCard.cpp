#include "DeviceCard.h"

#include <QEnterEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QVBoxLayout>

DeviceCard::DeviceCard(const Device& device, QWidget* parent)
    : QFrame(parent)
    , m_id(device.id)
    , m_device(device)
{
    setObjectName(QStringLiteral("DeviceCard"));
    setAttribute(Qt::WA_StyledBackground, true);
    setCursor(Qt::PointingHandCursor);
    setFixedWidth(216);

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(6);

    m_screen = new QLabel(this);
    m_screen->setObjectName(QStringLiteral("DeviceScreen"));
    m_screen->setAlignment(Qt::AlignCenter);
    m_screen->setFixedHeight(96);
    lay->addWidget(m_screen);

    auto* nameRow = new QHBoxLayout;
    m_name = new QLabel(this);
    m_name->setObjectName(QStringLiteral("DeviceName"));
    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("DeviceStatus"));
    nameRow->addWidget(m_name, 1);
    nameRow->addWidget(m_status, 0, Qt::AlignTop);
    lay->addLayout(nameRow);

    m_info = new QLabel(this);
    m_info->setObjectName(QStringLiteral("DeviceInfo"));
    m_info->setWordWrap(true);
    lay->addWidget(m_info, 1);

    applyStyle();
    refresh();
}

void DeviceCard::setDevice(const Device& device)
{
    m_id = device.id;
    m_device = device;
    refresh();
}

void DeviceCard::setSelected(bool selected)
{
    if (m_selected == selected)
        return;
    m_selected = selected;
    applyStyle();
}

void DeviceCard::applyStyle()
{
    QString border;
    QString bg = QStringLiteral("white");
    if (m_selected) {
        border = QStringLiteral("2px solid #2563eb");
        bg = QStringLiteral("#eff6ff");
    } else if (m_hover) {
        border = QStringLiteral("1px solid #94a3b8");
    } else {
        border = QStringLiteral("1px solid #e2e8f0");
    }

    setStyleSheet(QStringLiteral(
                      "DeviceCard { background:%1; border:%2; border-radius:10px; }"
                      "#DeviceName { font-weight:bold; color:#0f172a; font-size:13px; }"
                      "#DeviceStatus { font-size:14px; }"
                      "#DeviceInfo { color:#64748b; font-size:11px; }")
                      .arg(bg, border));
}

void DeviceCard::refresh()
{
    const bool online = m_device.isOnline();

    m_screen->setText(online ? QStringLiteral("●  ÇEVRİMİÇİ")
                            : QStringLiteral("○  ÇEVRİMDIŞI"));
    m_screen->setStyleSheet(
        QStringLiteral("#DeviceScreen { background:%1; border-radius:6px; color:%2; "
                       "font-size:12px; }")
            .arg(online ? QStringLiteral("#052e16") : QStringLiteral("#1e293b"),
                 online ? QStringLiteral("#4ade80") : QStringLiteral("#64748b")));

    m_name->setText(m_device.name.isEmpty() ? QStringLiteral("Bilinmeyen")
                                            : m_device.name);
    m_name->setToolTip(m_device.name);

    m_status->setText(online ? QStringLiteral("●") : QStringLiteral("○"));
    m_status->setStyleSheet(
        online ? QStringLiteral("color:#16a34a;") : QStringLiteral("color:#94a3b8;"));

    QStringList info;
    if (!m_device.ip.isEmpty())
        info << m_device.ip;
    info << m_device.roleTr();
    if (m_device.lastSeen.isValid())
        info << m_device.lastSeen.toLocalTime().toString(QStringLiteral("hh:mm:ss"));
    m_info->setText(info.join(QStringLiteral(" · ")));

    setToolTip(QStringLiteral("%1\n%2\nSon sinyal: %3")
                   .arg(m_device.name, m_device.roleTr(),
                        m_device.lastSeen.isValid()
                            ? m_device.lastSeen.toLocalTime().toString(
                                  QStringLiteral("dd.MM.yyyy hh:mm:ss"))
                            : QStringLiteral("—")));
}

void DeviceCard::mouseDoubleClickEvent(QMouseEvent* e)
{
    e->accept();
    emit activated(m_id);
}

void DeviceCard::mousePressEvent(QMouseEvent* e)
{
    QFrame::mousePressEvent(e);
    if (e->button() == Qt::LeftButton)
        emit selected(m_id);
}

void DeviceCard::enterEvent(QEnterEvent* e)
{
    QFrame::enterEvent(e);
    m_hover = true;
    applyStyle();
}

void DeviceCard::leaveEvent(QEvent* e)
{
    QFrame::leaveEvent(e);
    m_hover = false;
    applyStyle();
}
