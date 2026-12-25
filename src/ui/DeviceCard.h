#pragma once

#include <QFrame>

#include "supabase/Models.h"

class QLabel;

// Veyon tarzı monitör görünümünde tek bir bilgisayar kartı:
// ekran önizlemesi (yer tutucu), ad, durum rozeti ve IP bilgisi.
class DeviceCard : public QFrame {
    Q_OBJECT
public:
    explicit DeviceCard(const Device& device, QWidget* parent = nullptr);

    void setDevice(const Device& device);
    void setSelected(bool selected);
    QString deviceId() const { return m_id; }

signals:
    void activated(const QString& deviceId); // çift tık → canlı izleme
    void selected(const QString& deviceId);  // tek tık → seçim

protected:
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;

private:
    void refresh();
    void applyStyle();

    QString m_id;
    Device m_device;
    bool m_selected = false;
    bool m_hover = false;
    QLabel* m_screen = nullptr;   // koyu "ekran" alanı + durum yazısı
    QLabel* m_name = nullptr;
    QLabel* m_status = nullptr;   // Çevrimiçi / Çevrimdışı rozeti
    QLabel* m_info = nullptr;     // IP · rol · son sinyal
};
