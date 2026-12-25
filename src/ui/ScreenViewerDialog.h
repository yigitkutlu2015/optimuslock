#pragma once

#include <QDialog>

#include "supabase/Models.h"

class Agent;
class QLabel;
class QPushButton;
class ScreenReceiver;
class QShowEvent;
class QTimer;

// Öğretmen penceresi: seçili bilgisayarın ekranını canlı gösterir (VNC tarzı).
class ScreenViewerDialog : public QDialog {
    Q_OBJECT
public:
    ScreenViewerDialog(const Device& device, Agent* agent, QWidget* parent = nullptr);
    ~ScreenViewerDialog() override;

protected:
    void showEvent(QShowEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void closeEvent(QCloseEvent* e) override;

private slots:
    void tryConnect();
    void onFrame(const QImage& image);
    void onConnected();
    void onFailure(const QString& reason);
    void onDisconnected();
    void togglePause();

private:
    void render();

    Device m_device;
    Agent* m_agent = nullptr;
    ScreenReceiver* m_receiver = nullptr;
    QLabel* m_imageLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_statsLabel = nullptr;
    QPushButton* m_pauseBtn = nullptr;
    QTimer* m_retryTimer = nullptr;
    QTimer* m_statsTimer = nullptr;
    QImage m_currentFrame;
    QSize m_nativeSize;
    qint64 m_frameCount = 0;
    int m_fpsShown = 0;
    int m_recentFrames = 0;
    int m_retryCount = 0;
    bool m_paused = false;
    bool m_connectedOnce = false;
    bool m_userClosed = false;
};
