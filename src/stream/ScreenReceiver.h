#pragma once

#include <QImage>
#include <QObject>
#include <QSize>

class QByteArray;
class QJsonObject;
class QTcpSocket;

// Öğretmen tarafı: ScreenStreamer'a bağlanan, JPEG kareleri alan istemci.
class ScreenReceiver : public QObject {
    Q_OBJECT
public:
    explicit ScreenReceiver(QObject* parent = nullptr);
    ~ScreenReceiver() override;

    void connectTo(const QString& host, const QString& deviceId, quint16 port);
    void disconnectFromHost();
    bool isConnected() const;

    // Uzaktan girdi gönder (fare/klavye) — yalnızca bağlıysa anlamlı.
    // payload örn.: {"op":"move","x":0.5,"y":0.5}
    bool sendInput(const QJsonObject& payload);

signals:
    void connected();
    void frameReceived(const QImage& image);
    void connectionFailed(const QString& reason);
    void disconnected();

private:
    void onReadyRead();
    void fail(const QString& reason);

    QTcpSocket* m_socket = nullptr;
    QByteArray* m_buffer = nullptr;
    bool m_handshakeDone = false;
    bool m_failed = false;
};
