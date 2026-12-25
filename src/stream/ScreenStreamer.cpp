#include "ScreenStreamer.h"

#include "platform/RemoteInput.h"

#include <QBuffer>
#include <QByteArray>
#include <QDebug>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPixmap>
#include <QScreen>
#include <QTcpSocket>
#include <QtEndian>

#include <cstring>

namespace {
constexpr int kFpsIntervalMs = 250; // ~4 fps
constexpr int kMaxWidth = 1280;     // bant genişliği için üst sınır
constexpr int kJpegQuality = 60;
constexpr qint64 kMaxQueuedBytes = 4 * 1024 * 1024; // yavaş istemci için tampon sınırı
constexpr int kMaxHandshakeBytes = 512;
constexpr int kHandshakeTimeoutMs = 5000;
constexpr int kMaxInputBytes = 16 * 1024; // istemciden gelen tek bir girdi satırı
constexpr char kMagic[] = "OLSCREEN 1 ";
constexpr int kMagicLen = 11; // strlen(kMagic)
} // namespace

ScreenStreamer::ScreenStreamer(std::function<QString()> deviceIdProvider, QObject* parent)
    : QObject(parent)
    , m_deviceId(std::move(deviceIdProvider))
{
    connect(&m_server, &QTcpServer::newConnection, this, &ScreenStreamer::onNewConnection);
    m_captureTimer.setInterval(kFpsIntervalMs);
    connect(&m_captureTimer, &QTimer::timeout, this, &ScreenStreamer::captureFrame);
}

bool ScreenStreamer::start(QString* error)
{
    if (m_server.isListening())
        return true;
    if (!m_server.listen(QHostAddress::AnyIPv4, kPort)) {
        if (error)
            *error = QStringLiteral("Yayın portu açılamadı (%1): %2")
                         .arg(kPort)
                         .arg(m_server.errorString());
        return false;
    }
    return true;
}

void ScreenStreamer::stop()
{
    m_captureTimer.stop();
    const auto pending = m_pending.keys();
    for (QTcpSocket* sock : pending) {
        if (sock) {
            sock->disconnect(this);
            sock->abort();
            sock->deleteLater();
        }
    }
    m_pending.clear();
    m_inbox.clear();

    const auto clients = m_clients;
    for (QTcpSocket* sock : clients) {
        if (sock) {
            sock->disconnect(this);
            sock->abort();
            sock->deleteLater();
        }
    }
    const bool hadClients = !clients.isEmpty();
    m_clients.clear();
    m_server.close();
    if (hadClients)
        emit clientsChanged(0);
}

void ScreenStreamer::onNewConnection()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket* sock = m_server.nextPendingConnection();
        m_pending.insert(sock, QByteArray());
        connect(sock, &QTcpSocket::readyRead, this, [this, sock] { onClientData(sock); });
        connect(sock, &QTcpSocket::disconnected, this, [this, sock] { removeClient(sock); });
        // Kimlik doğrulaması zamanında gelmezse bağlantıyı kes
        QTimer::singleShot(kHandshakeTimeoutMs, sock, [this, sock] {
            if (m_pending.contains(sock)) {
                m_pending.remove(sock);
                sock->disconnect(this);
                sock->abort();
                sock->deleteLater();
            }
        });
    }
}

void ScreenStreamer::onClientData(QTcpSocket* sock)
{
    auto it = m_pending.find(sock);
    if (it == m_pending.end()) {
        // Doğrulanmış istemciden gelen girdi satırları (uzaktan kontrol)
        QByteArray& inbox = m_inbox[sock];
        inbox.append(sock->readAll());
        if (inbox.size() > kMaxInputBytes * 4) {
            inbox.clear(); // taşıma: kötü niyetli ya da bozuk veri
            return;
        }
        int nl = -1;
        while ((nl = inbox.indexOf('\n')) >= 0) {
            const QByteArray line = inbox.left(nl);
            inbox.remove(0, nl + 1);
            handleInputLine(sock, line);
        }
        return;
    }
    it->append(sock->readAll());
    if (it->size() > kMaxHandshakeBytes) {
        reject(sock, "ERR el sıkışma fazla uzun\n");
        return;
    }
    const int nl = it->indexOf('\n');
    if (nl < 0)
        return;
    const QByteArray line = it->left(nl);
    authenticate(sock, line);
}

// İstemciden "INP {json}\n" biçiminde gelen uzaktan girdi komutu.
// JSON tek satırdadır: {"op":"move|button|key|text", ...}
void ScreenStreamer::handleInputLine(QTcpSocket* sock, const QByteArray& line)
{
    Q_UNUSED(sock)
    if (!line.startsWith("INP "))
        return;
    const QJsonDocument doc = QJsonDocument::fromJson(line.mid(4));
    if (!doc.isObject())
        return;
    const QJsonObject o = doc.object();
    const QString op = o.value(QLatin1String("op")).toString();
    const double x = o.value(QLatin1String("x")).toDouble(-1.0);
    const double y = o.value(QLatin1String("y")).toDouble(-1.0);

    QString err;
    if (op == QLatin1String("move")) {
        err = RemoteInput::move(x, y);
    } else if (op == QLatin1String("button")) {
        err = RemoteInput::button(x, y, o.value(QLatin1String("b")).toInt(1),
                                  o.value(QLatin1String("d")).toBool());
    } else if (op == QLatin1String("key")) {
        err = RemoteInput::key(o.value(QLatin1String("k")).toString(),
                               o.value(QLatin1String("t")).toString(),
                               quint32(o.value(QLatin1String("m")).toDouble(0)),
                               o.value(QLatin1String("d")).toBool());
    } else if (op == QLatin1String("text")) {
        err = RemoteInput::text(o.value(QLatin1String("s")).toString());
    }
    if (!err.isEmpty())
        qWarning() << "Uzaktan girdi uygulanamadı:" << err;
}

void ScreenStreamer::authenticate(QTcpSocket* sock, const QByteArray& rawLine)
{
    m_pending.remove(sock);
    const QByteArray line = rawLine.trimmed();
    const bool shapeOk = line.startsWith(kMagic);
    const QString myId = m_deviceId ? m_deviceId() : QString();
    // Kimlik henüz kaydedilmemişse kabul et (ilk heartbeat'e kadar geçen süre)
    const bool idOk = shapeOk && (myId.isEmpty()
                                  || QString::fromUtf8(line.mid(kMagicLen)) == myId);
    if (!idOk) {
        reject(sock, "ERR yetkisiz\n");
        return;
    }
    sock->write("OK\n");
    m_clients.append(sock);
    setCaptureEnabled(true);
    emit clientsChanged(m_clients.size());
}

void ScreenStreamer::reject(QTcpSocket* sock, const QByteArray& reason)
{
    m_pending.remove(sock);
    sock->write(reason);
    sock->flush();
    sock->disconnectFromHost();
    // disconnected sinyali removeClient'ı çağırır
}

void ScreenStreamer::removeClient(QTcpSocket* sock)
{
    const bool wasPending = m_pending.remove(sock) > 0;
    m_inbox.remove(sock);
    const bool wasClient = m_clients.removeOne(sock);
    if (wasClient || wasPending) {
        sock->disconnect(this);
        sock->deleteLater();
    }
    if (wasClient) {
        if (m_clients.isEmpty())
            m_captureTimer.stop();
        emit clientsChanged(m_clients.size());
    }
}

void ScreenStreamer::setCaptureEnabled(bool on)
{
    if (on && !m_captureTimer.isActive())
        m_captureTimer.start();
}

void ScreenStreamer::captureFrame()
{
    if (m_clients.isEmpty()) {
        m_captureTimer.stop();
        return;
    }
    QScreen* screen = QGuiApplication::primaryScreen();
    if (!screen)
        return;
    const QPixmap px = screen->grabWindow(0);
    if (px.isNull())
        return; // örn. Wayland: yakalama desteklenmiyor

    QImage img = px.toImage().convertToFormat(QImage::Format_RGB32);
    if (img.width() > kMaxWidth)
        img = img.scaledToWidth(kMaxWidth, Qt::FastTransformation);

    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    if (!buffer.open(QIODevice::WriteOnly) || !img.save(&buffer, "JPEG", kJpegQuality)
        || jpeg.isEmpty())
        return;

    QByteArray frame;
    frame.resize(4 + jpeg.size());
    qToBigEndian<quint32>(static_cast<quint32>(jpeg.size()),
                          reinterpret_cast<uchar*>(frame.data()));
    std::memcpy(frame.data() + 4, jpeg.constData(), static_cast<size_t>(jpeg.size()));

    for (QTcpSocket* sock : std::as_const(m_clients)) {
        if (!sock || sock->state() != QAbstractSocket::ConnectedState)
            continue;
        if (sock->bytesToWrite() > kMaxQueuedBytes)
            continue; // yavaş istemci: bu kareyi atla, birikimi önle
        sock->write(frame);
    }
}
