#pragma once

#include <QWizard>

#include "app/AppConfig.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QTextBrowser;
class QTimer;

// 1) Kurulum türü: öğrenci / öğretmen
class RolePage : public QWizardPage {
    Q_OBJECT
public:
    explicit RolePage(QWidget* parent = nullptr);

    bool isComplete() const override;
    bool validatePage() override;

protected:
    void initializePage() override;

private:
    QRadioButton* m_student = nullptr;
    QRadioButton* m_teacher = nullptr;
};

// 2) KVKK + Gizlilik + Kullanım Koşulları onayı (iki rol için aynı adım)
class LegalPage : public QWizardPage {
    Q_OBJECT
public:
    explicit LegalPage(QWidget* parent = nullptr);

    bool validatePage() override;

protected:
    void initializePage() override;

private:
    QTextBrowser* m_text = nullptr;
    QCheckBox* m_acceptKvkk = nullptr;
    QCheckBox* m_acceptPrivacy = nullptr;
    QCheckBox* m_acceptTerms = nullptr;
};

// 3) Supabase adresi + anon anahtar + kurum bilgisi (çok kiracılık)
class SupabasePage : public QWizardPage {
    Q_OBJECT
public:
    explicit SupabasePage(QWidget* parent = nullptr);

    bool validatePage() override;

protected:
    void initializePage() override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private slots:
    void testConnection();
    void importFromFile();

private:
    bool applyConfigFile(const QString& path);
    void autoDetectFile();

    QLineEdit* m_url = nullptr;
    QLineEdit* m_key = nullptr;
    QLineEdit* m_kurumKod = nullptr;
    QLineEdit* m_kurumAd = nullptr;
    QPushButton* m_importBtn = nullptr;
    QPushButton* m_testBtn = nullptr;
    QLabel* m_status = nullptr;
    bool m_testedOk = false;
    QString m_testedUrl;
    QString m_testedKey;
};

// 4) Cihaz ekleme: telefonla QR tarama veya elle ad girme
class NamePage : public QWizardPage {
    Q_OBJECT
public:
    explicit NamePage(QWidget* parent = nullptr);

    bool isComplete() const override;
    bool validatePage() override;

protected:
    void initializePage() override;
    void cleanupPage() override;

private slots:
    void pollDevice();

private:
    void resetEnrollment();
    void setQrMode(bool qr);
    void updateStatus();

    QRadioButton* m_qrRadio = nullptr;
    QRadioButton* m_manualRadio = nullptr;
    QWidget* m_qrPanel = nullptr;
    QWidget* m_manualPanel = nullptr;
    QLabel* m_qrImage = nullptr;
    QLabel* m_qrStatus = nullptr;
    QLineEdit* m_name = nullptr;
    QTimer* m_timer = nullptr;

    QString m_deviceId;      // QR'da üretilen bekleyen kayıt kimliği
    bool m_registered = false;
    QString m_registeredName;
    QString m_builtFor;      // QR'ın üretildiği bağlantı özeti (url|key|kod)
    int m_waitSec = 0;
};

// 5) Özet ve bitirme
class FinishPage : public QWizardPage {
    Q_OBJECT
public:
    explicit FinishPage(QWidget* parent = nullptr);

    bool autoStartChecked() const;

protected:
    void initializePage() override;

private:
    QLabel* m_summary = nullptr;
    QCheckBox* m_autoStart = nullptr;
};

class SetupWizard : public QWizard {
    Q_OBJECT
public:
    enum PageId { PageRole, PageLegal, PageSupabase, PageName, PageFinish };

    explicit SetupWizard(QWidget* parent = nullptr);

    AppConfig resultConfig() const { return m_cfg; }

    void setRole(const QString& role);
    QString role() const { return m_cfg.role; }
    void setSupabase(const QString& url, const QString& key);
    void setKurum(const QString& kod, const QString& ad);
    void setComputerName(const QString& name);
    void setDeviceId(const QString& id);
    void setLegalAccepted();

    void accept() override;

private:
    AppConfig m_cfg;
};
