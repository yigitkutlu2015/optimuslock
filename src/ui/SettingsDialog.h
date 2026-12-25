#pragma once

#include <QDialog>

#include "app/AppConfig.h"

class Agent;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTextBrowser;

// Uygulama ayarları (öğretmen ve öğrenci rolünde ortak).
// Düzen: üstte sekmeler (Genel / Sunucu / Ekran İzleme / Hakkında / Kaldır),
// altta Kaydet–İptal. Kendi uygulama tarzımızı kullanır (Veyon değil).
//
// "Kaldır" sekmesi, Windows kaldırma kilidinin uygulama tarafıdır:
// optimuslock-kurulum.json içindeki anahtar kurulu yapılandırmayla
// doğrulanmadan izin belirteci üretilmez; izin belirteci olmadan da
// kaldırma programı çalışmaz (bkz. installer\OptimusLock.nsi customUnInit).
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(Agent* agent, QWidget* parent = nullptr);

private slots:
    void testConnection();
    void chooseUninstallJson();
    void uninstallApplication();
    void accept() override;

private:
    QWidget* buildGeneralTab();
    QWidget* buildServerTab();
    QWidget* buildStreamTab();
    QWidget* buildAboutTab();
    QWidget* buildUninstallTab();
    bool validateServerFields();
    bool validateUninstallJson(const QString& path, QString* error) const;
    void refreshUninstallState();
    QString defaultUninstallJsonPath() const;
    QString uninstallerPath() const;
    void restartApplication();

    Agent* m_agent = nullptr;
    AppConfig m_cfg;

    // Genel
    QLineEdit* m_name = nullptr;
    QCheckBox* m_autoStart = nullptr;
    QCheckBox* m_taskGuard = nullptr;

    // Sunucu
    QLineEdit* m_url = nullptr;
    QLineEdit* m_key = nullptr;
    QPushButton* m_testBtn = nullptr;
    QLabel* m_testStatus = nullptr;

    // Ekran izleme (salt okunur bilgi)
    // Hakkında
    QLabel* m_legalInfo = nullptr;

    // Kaldır (Windows kaldırma kilidi)
    QLineEdit* m_uninstallPath = nullptr;
    QLabel* m_uninstallStatus = nullptr;
    QPushButton* m_uninstallBtn = nullptr;
};
