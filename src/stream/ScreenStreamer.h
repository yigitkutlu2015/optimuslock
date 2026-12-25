#pragma once

#include <QHash>
#include <QList>
#include <QObject>
#include <QTcpServer>
#include <QTimer>

#include <functional>

class QTcpSocket;

// Öğrenci tarafı ekran yayın sunucusu (VNC tarzı, JPEG kare akışı).
// Öğretmen istemcisi bağlanır, cihaz kimliğini doğrular ve kareleri alır.
// Protokol: istemci  "OLSCREEN 1 <deviceId>\n" yazar;
//           sunucu   "OK\n" ya da "ERR <sebep>\n" yanıtlar;
//           ardından her kare: 4 byte big-endian uzunluk + JPEG verisi.
class ScreenStreamer : public QObject {
    Q_OBJECT
public:
    static constexpr quint16 kPort = 5901;

    explicit ScreenStreamer(std::function<QString()> deviceIdProvider,
                            QObject* parent = nullptr);

    bool start(QString* error = nullptr);
    void stop();
    bool isActive() const { return m_server.isListening(); }
    int clientCount() const { return m_clients.size(); }

signals:
    void clientsChanged(int count);

private:
    void onNewConnection();
    void onClientData(QTcpSocket* sock);
    void handleInputLine(QTcpSocket* sock, const QByteArray& line);
    void authenticate(QTcpSocket* sock, const QByteArray& rawLine);
    void reject(QTcpSocket* sock, const QByteArray& reason);
    void removeClient(QTcpSocket* sock);
    void captureFrame();
    void setCaptureEnabled(bool on);

    std::function<QString()> m_deviceId;
    QTcpServer m_server;
    QTimer m_captureTimer;
    QHash<QTcpSocket*, QByteArray> m_pending; // kimlik bekleyen bağlantılar
    QHash<QTcpSocket*, QByteArray> m_inbox;   // doğrulanmış istemciden gelen satırlar
    QList<QTcpSocket*> m_clients;             // doğrulanmış izleyiciler
};
