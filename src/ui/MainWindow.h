#pragma once

#include <QHash>
#include <QList>
#include <QWidget>

#include "supabase/Models.h"

class Agent;
class QAction;
class QGridLayout;
class QLabel;
class QLineEdit;
class QScrollArea;
class QStackedWidget;
class QTableWidget;
class QToolBar;
class QToolButton;
class QVBoxLayout;
class DeviceCard;

// Öğretmen ekranı: sınıftaki bilgisayarları izler ve komut gönderir.
// Cihaz gösterimi Veyon tarzındadır: üstte araç çubuğu + arama kutusu,
// altında monitör (kart ızgarası) / liste (tablo) görünümü, en altta durum çubuğu.
class MainWindow : public QWidget {
    Q_OBJECT
public:
    explicit MainWindow(Agent* agent, QWidget* parent = nullptr);

protected:
    void resizeEvent(QResizeEvent* e) override;

private slots:
    void onDevicesUpdated(const QList<Device>& devices);
    void onCommandLogUpdated(const QList<Command>& commands);
    void refreshNow();
    void onSelectionChanged();
    void openLiveView();
    void openLiveViewForRow(int row, int column);
    void openControl();
    void applyFilter();
    void setMonitorView(bool monitor);

private:
    void buildUi();
    void buildToolbar(QVBoxLayout* root);
    void buildDeviceViews(QVBoxLayout* root);
    void buildMonitorView();
    void rebuildCards();
    void relayoutCards();
    void syncCardSelection(const QString& selectedId);
    void updateSummary(const QList<Device>& devices);
    QString resolveTarget(bool* ok);
    QString targetDescription(const QString& target);
    void sendCommandTo(const QString& target, const QString& type, const QJsonObject& payload,
                       const QString& successText);
    void sendToTarget(const QString& type, const QJsonObject& payload, const QString& successText);
    void sendFileToTarget();
    void showLiveView(const Device& device);
    void showControl(const Device& device);
    bool rowMatchesFilter(int row) const;

    Agent* m_agent = nullptr;
    QList<Device> m_devices;
    bool m_updatingUi = false;
    QString m_filter;

    // Üst alan
    QLabel* m_summaryLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLineEdit* m_filterEdit = nullptr;
    QToolButton* m_monitorBtn = nullptr;
    QToolButton* m_listBtn = nullptr;

    // Cihaz görünümleri (Veyon tarzı: monitör ızgarası + liste)
    QStackedWidget* m_viewStack = nullptr;
    QScrollArea* m_monitorScroll = nullptr;
    QWidget* m_monitorHost = nullptr;
    QGridLayout* m_monitorGrid = nullptr;
    QList<DeviceCard*> m_cards;
    QHash<QString, int> m_rowById;

    QTableWidget* m_deviceTable = nullptr;
    QTableWidget* m_logTable = nullptr;
    QToolBar* m_toolbar = nullptr;
    QAction* m_lockAction = nullptr;
    QAction* m_unlockAction = nullptr;
    QAction* m_guardAction = nullptr;
};
