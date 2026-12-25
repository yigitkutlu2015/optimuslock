#pragma once

#include <QObject>

class AppConfig;

// Görev yöneticisi engelini açar/kapatır ve kalıcı olarak kaydeder.
class TaskGuard : public QObject {
    Q_OBJECT
public:
    explicit TaskGuard(AppConfig* cfg, QObject* parent = nullptr);

    bool isEnabled() const;
    void setEnabled(bool on);

signals:
    void changed(bool enabled);

private:
    AppConfig* m_cfg = nullptr;
};
