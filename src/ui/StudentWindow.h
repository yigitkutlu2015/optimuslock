#pragma once

#include <QTimer>
#include <QWidget>

class Agent;
class QLabel;
class QSystemTrayIcon;
class QTimer;

// Öğrenci modu: küçük durum penceresi + tepsi simgesi; uygulama arka planda çalışır.
class StudentWindow : public QWidget {
    Q_OBJECT
public:
    explicit StudentWindow(Agent* agent, QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* e) override;

private slots:
    void updateStatus();
    void toggleWindow();
    void quitApp();

private:
    void buildUi();
    void buildTray();

    Agent* m_agent = nullptr;
    QSystemTrayIcon* m_tray = nullptr;
    QLabel* m_lblConn = nullptr;
    QLabel* m_lblWeb = nullptr;
    QLabel* m_lblApp = nullptr;
    QLabel* m_lblGuard = nullptr;
    QLabel* m_lblLock = nullptr;
    QLabel* m_lblLastFile = nullptr;
    QTimer m_timer;
    QString m_lastError;
    bool m_exiting = false;
};
