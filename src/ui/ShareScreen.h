#pragma once

#include <QImage>
#include <QWidget>

class QLabel;
class QCloseEvent;
class QKeyEvent;
class QResizeEvent;
class QTimer;
class ScreenReceiver;

// Öğretmen ekranının öğrenci bilgisayarında gösterildiği pencere.
//
// Özellikler:
//   - Tam ekran, çerçevesiz, her zaman üstte (çoklu monitörü kapsar)
//   - Klavyeyle ASLA kapatılamaz: Esc, Alt+F4, Win, Alt+Tab vb.
//     tuşlar platform katmanında yutulur; closeEvent yok sayılır.
//     Pencere yalnızca "screen_share / enabled=false" komutuyla kapanır.
//   - Öğretmenin ScreenStreamer yayınına (varsayılan 5901) bağlanır,
//     JPEG kareleri kesintisizde yeniden bağlanır.
class ShareScreen : public QWidget {
    Q_OBJECT
public:
    ShareScreen(const QString& host, const QString& teacherId, quint16 port,
                QWidget* parent = nullptr);
    ~ShareScreen() override;

    // Tüm ekranları kapla, göster ve klavyeyi yakala.
    void present();

protected:
    void closeEvent(QCloseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void changeEvent(QEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private slots:
    void tryConnect();
    void onFrame(const QImage& image);
    void onFailure(const QString& reason);
    void onDisconnected();
    void keepAlive();

private:
    void render();
    void showText(const QString& text);

    QString m_host;
    QString m_teacherId;
    quint16 m_port = 5901;

    QLabel* m_label = nullptr;
    ScreenReceiver* m_receiver = nullptr;
    QTimer* m_retryTimer = nullptr;
    QTimer* m_keepAlive = nullptr;

    QImage m_currentFrame;
    bool m_hasFrame = false;
    bool m_grabbed = false;
    bool m_stopped = false;
};
