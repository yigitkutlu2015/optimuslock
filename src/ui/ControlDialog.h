#pragma once

#include <QDialog>
#include <QElapsedTimer>

#include "supabase/Models.h"

class Agent;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QShowEvent;
class QResizeEvent;
class QTimer;
class ScreenReceiver;

// Öğretmen penceresi: seçili bilgisayarın ekranını CANLI gösterir ve
// isteğe bağlı olarak fare/klavye girdisini uzaktan gönderir (VNC tarzı).
//
// Görüntü akışı ScreenStreamer (5901) üzerinden JPEG kareler hâlinde gelir;
// girdi olayları aynı bağlantının üzerinde "INP {json}" satırları olarak
// gönderilir ve öğrenci tarafında RemoteInput ile uygulanır.
class ControlDialog : public QDialog {
    Q_OBJECT
public:
    ControlDialog(const Device& device, Agent* agent, QWidget* parent = nullptr);
    ~ControlDialog() override;

protected:
    void showEvent(QShowEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void closeEvent(QCloseEvent* e) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private slots:
    void tryConnect();
    void onFrame(const QImage& image);
    void onConnected();
    void onFailure(const QString& reason);
    void onDisconnected();
    void toggleControl(bool on);
    void submitText();
    void sendQuickKey(const QString& name);
    void sendLock(bool lock);

private:
    void render();
    bool controlActive() const;
    bool sendInput(const QJsonObject& payload);
    void sendKeyEvent(QKeyEvent* e, bool down);
    bool mapToNative(const QPoint& pos, double& nx, double& ny) const;

    Device m_device;
    Agent* m_agent = nullptr;
    ScreenReceiver* m_receiver = nullptr;
    QLabel* m_imageLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_statsLabel = nullptr;
    QLabel* m_hintLabel = nullptr;
    QPushButton* m_controlBtn = nullptr;
    QPushButton* m_pauseBtn = nullptr;
    QLineEdit* m_textEdit = nullptr;
    QPushButton* m_sendTextBtn = nullptr;
    QTimer* m_retryTimer = nullptr;
    QTimer* m_statsTimer = nullptr;
    QElapsedTimer m_moveThrottle;
    QImage m_currentFrame;
    QSize m_nativeSize;
    qint64 m_frameCount = 0;
    int m_fpsShown = 0;
    int m_recentFrames = 0;
    int m_retryCount = 0;
    bool m_paused = false;
    bool m_controlOn = false;
    bool m_connectedOnce = false;
    bool m_userClosed = false;
};
