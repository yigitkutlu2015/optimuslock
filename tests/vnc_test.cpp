// ScreenStreamer <-> ScreenReceiver uçtan uca testi.
// Sunucuyu ve istemciyi aynı süreçte çalıştırır, bir kare alıp kaydeder.
#include "stream/ScreenReceiver.h"
#include "stream/ScreenStreamer.h"

#include <QFile>
#include <QGuiApplication>
#include <QTimer>

int main(int argc, char* argv[])
{
    QGuiApplication app(argc, argv);

    const QString goodId = QStringLiteral("11111111-2222-3333-4444-555555555555");
    const bool testWrongId = argc > 1 && qstrcmp(argv[1], "--wrong-id") == 0;
    const QString useId = testWrongId ? QStringLiteral("bad-id") : goodId;

    ScreenStreamer streamer([goodId] { return goodId; });
    QString err;
    if (!streamer.start(&err)) {
        qWarning() << "Sunucu başlatılamadı:" << err;
        return 2;
    }
    qInfo() << "Sunucu dinliyor, port" << ScreenStreamer::kPort;

    ScreenReceiver receiver;
    int frames = 0;
    QImage firstFrame;

    QObject::connect(&receiver, &ScreenReceiver::connected, [] { qInfo() << "El sıkışma OK"; });
    QObject::connect(&receiver, &ScreenReceiver::frameReceived,
                     [&](const QImage& img) {
                         ++frames;
                         if (frames == 1) {
                             firstFrame = img;
                             qInfo() << "İlk kare:" << img.size() << "format" << img.format();
                         }
                     });
    QObject::connect(&receiver, &ScreenReceiver::connectionFailed,
                     [&](const QString& reason) {
                         qInfo() << "Bağlantı reddedildi/başarısız:" << reason;
                         if (testWrongId) {
                             qInfo() << "TEST OK (yetkisiz kimlik reddedildi)";
                             QTimer::singleShot(200, &app, &QGuiApplication::quit);
                         } else {
                             qWarning() << "TEST FAILED (bağlantı hatası)";
                             app.exit(1);
                         }
                     });
    QObject::connect(&receiver, &ScreenReceiver::disconnected, [&] {
        qInfo() << "Bağlantı kapandı";
    });

    receiver.connectTo(QStringLiteral("127.0.0.1"), useId, ScreenStreamer::kPort);

    // Sonuç kontrolü
    QTimer::singleShot(6000, [&] {
        if (testWrongId) {
            if (frames > 0) {
                qWarning() << "TEST FAILED (yetkisiz kimlik kare aldı)";
                app.exit(1);
            }
            qInfo() << "TEST OK (yetkisiz kimlik kare alamadı)";
            app.exit(0);
            return;
        }
        if (frames < 3) {
            qWarning() << "TEST FAILED — kare sayısı:" << frames;
            app.exit(1);
            return;
        }
        if (!firstFrame.isNull()) {
            QFile f(QStringLiteral("vnc_test_frame.jpg"));
            if (f.open(QIODevice::WriteOnly))
                firstFrame.save(&f, "JPEG", 80);
        }
        qInfo() << "TEST OK — kare sayısı:" << frames << "ilk kare kaydedildi";
        app.exit(0);
    });

    return app.exec();
}
