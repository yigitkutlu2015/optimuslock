#include "ScreenReceiver.h"

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpSocket>
#include <QtEndian>

namespace {
constexpr int kMaxFrameBytes = 16 * 1024 * 1024; // JPEG kare üst sınırı
}

ScreenReceiver::ScreenReceiver(QObject* parent)
    : QObject(parent)
    , m_buffer(new QByteArray)
{
}

ScreenReceiver::~ScreenReceiver()
{
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->abort();
        m_socket->deleteLater();
    }
    delete m_buffer;
}

void ScreenReceiver::connectTo(const QString& host, const QString& deviceId, quint16 port)
{
    disconnectFromHost();
    m_handshakeDone = false;
    m_failed = false;
    m_buffer->clear();

    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::connected, this, [this, deviceId]() {
        m_socket->write("OLSCREEN 1 " + deviceId.toUtf8() + "\n");
    });
    connect(m_socket, &QTcpSocket::readyRead, this, &ScreenReceiver::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, [this]() {
        if (m_socket) {
            m_socket->deleteLater();
            m_socket = nullptr;
        }
        if (!m_failed)
            emit disconnected();
    });
    connect(m_socket, &QAbstractSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) {
                if (m_failed)
                    return;
                const QString reason =
                    m_socket ? m_socket->errorString() : QStringLiteral("Bilinmeyen hata");
                fail(reason);
            });
    m_socket->connectToHost(host, port);
}

void ScreenReceiver::disconnectFromHost()
{
    if (!m_socket)
        return;
    m_socket->disconnect(this);
    m_socket->abort();
    m_socket->deleteLater();
    m_socket = nullptr;
    m_handshakeDone = false;
}

bool ScreenReceiver::isConnected() const
{
    return m_socket && m_handshakeDone
           && m_socket->state() == QAbstractSocket::ConnectedState;
}

bool ScreenReceiver::sendInput(const QJsonObject& payload)
{
    if (!isConnected())
        return false;
    const QByteArray line = "INP " + QJsonDocument(payload).toJson(QJsonDocument::Compact) + "\n";
    m_socket->write(line);
    return true;
}

void ScreenReceiver::fail(const QString& reason)
{
    if (m_failed)
        return;
    m_failed = true;
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->abort();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    emit connectionFailed(reason);
}

void ScreenReceiver::onReadyRead()
{
    if (!m_socket)
        return;
    m_buffer->append(m_socket->readAll());

    if (!m_handshakeDone) {
        const int nl = m_buffer->indexOf('\n');
        if (nl < 0)
            return;
        const QByteArray line = m_buffer->left(nl).trimmed();
        m_buffer->remove(0, nl + 1);
        if (line == "OK") {
            m_handshakeDone = true;
            emit connected();
        } else {
            fail(QString::fromUtf8(line.startsWith("ERR") ? line.mid(4).trimmed() : line));
        }
        return;
    }

    // Kareler: 4 byte big-endian uzunluk + JPEG
    while (m_handshakeDone) {
        if (m_buffer->size() < 4)
            return;
        const quint32 len =
            qFromBigEndian<quint32>(reinterpret_cast<const uchar*>(m_buffer->constData()));
        if (len == 0 || len > quint32(kMaxFrameBytes)) {
            fail(QStringLiteral("Geçersiz kare uzunluğu (%1)").arg(len));
            return;
        }
        if (m_buffer->size() < qsizetype(4) + len)
            return;
        const QImage img =
            QImage::fromData(reinterpret_cast<const uchar*>(m_buffer->constData()) + 4, int(len),
                             "JPG");
        m_buffer->remove(0, qsizetype(4) + len);
        if (!img.isNull())
            emit frameReceived(img);
    }
}
