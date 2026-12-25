#pragma once

#include <QWidget>

class QLabel;
class QTimer;

// Tam ekran, çerçevesiz kilit ekranı. Kapatma ve kısayol tuşları platform
// katmanı (Windows düşük seviyeli klavye kancası / X11 klavye yakalama) ile engellenir.
class LockScreen : public QWidget {
    Q_OBJECT
public:
    explicit LockScreen(const QString& computerName, QWidget* parent = nullptr);

    void showLock(const QString& message);
    void hideLock();
    void reassert(const QString& message);

protected:
    void closeEvent(QCloseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void changeEvent(QEvent* e) override;

private slots:
    void keepAlive();

private:
    QString m_computerName;
    QLabel* m_messageLabel = nullptr;
    QLabel* m_timeLabel = nullptr;
    QTimer* m_keepAlive = nullptr;
    bool m_grabbed = false;
};
