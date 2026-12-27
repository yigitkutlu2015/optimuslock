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
class QStyle;
class QTableWidget;
class QTextEdit;
class QToolBar;
class QToolButton;
class QVBoxLayout;
class QHBoxLayout;
class DeviceCard;

// Öğretmen ekranı: sınıftaki bilgisayarları izler ve komut gönderir.
// Arayüz Veyon tarzındadır:
//   solda  — koyu renkli gezinme menüsü (Cihazlar, Uzaktan Kapat, Ses & Mesaj,
//            Engeller & Görevler, Ekran & Dosya, Kapatılan, Ayarlar, Hakkında)
//   sağda  — seçilen sayfa; her sayfadaki tuşlar gerçekten komut gönderir
//   altta  — durum çubuğu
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

    // Gezinme
    void showPage(int index);
    void showAbout();

    // Uzaktan Kapat sayfası
    void doShutdown();
    void doRestart();
    void doLogoff();

    // Ses & Mesaj sayfası
    void doVolumeUp();
    void doVolumeDown();
    void doToggleMute();
    void doSendMessage();

    // Engeller & Görevler sayfası
    void doWebBlock();
    void doWebUnblock();
    void doAppBlock();
    void doAppUnblock();
    void doKillTask();
    void doTaskGuard(bool on);
    void doAutoStart(bool on);
    void doDesktopShortcut();

    // Ekran & Dosya sayfası
    void doScreenshot();
    void doOpenPath();
    void doScreenShare(bool on);

private:
    void buildUi();
    void buildSidebar(QHBoxLayout* body);
    void buildToolbar(QVBoxLayout* root);
    void buildDeviceViews(QVBoxLayout* root);
    void buildMonitorView();
    QWidget* buildPowerPage();
    QWidget* buildSoundPage();
    QWidget* buildGuardPage();
    QWidget* buildScreenPage();
    QWidget* buildLogPage();
    void rebuildCards();
    void relayoutCards();
    void syncCardSelection(const QString& selectedId);
    void updateSummary(const QList<Device>& devices);
    QString resolveTarget(bool* ok);
    QString targetDescription(const QString& target);
    QString currentTargetText() const;
    bool askTarget(const QString& islem, QString* target);
    QLabel* makeTargetLabel();
    void sendCommandTo(const QString& target, const QString& type, const QJsonObject& payload,
                       const QString& successText);
    void sendToTarget(const QString& type, const QJsonObject& payload, const QString& successText);
    void sendFileToTarget();
    void showLiveView(const Device& device);
    void showControl(const Device& device);
    bool rowMatchesFilter(int row) const;
    void fillLogTable(QTableWidget* table, const QList<Command>& commands);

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

    // Sol menü + sayfalar
    QStackedWidget* m_pages = nullptr;
    QHash<int, QToolButton*> m_navButtons;
    QLabel* m_connLabel = nullptr;
    QList<QLabel*> m_targetLabels;
    QTableWidget* m_allLogTable = nullptr;
    QTextEdit* m_msgEdit = nullptr;
    QLineEdit* m_webEdit = nullptr;
    QLineEdit* m_appEdit = nullptr;
    QLineEdit* m_taskEdit = nullptr;
    QLineEdit* m_pathEdit = nullptr;
    QToolButton* m_muteBtn = nullptr;
    QToolButton* m_guardPageBtn = nullptr;
    QToolButton* m_autoStartBtn = nullptr;
    QToolButton* m_shareBtn = nullptr;
};
