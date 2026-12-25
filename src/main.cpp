#include "app/AppConfig.h"
#include "core/Agent.h"
#include "platform/Platform.h"
#include "ui/MainWindow.h"
#include "ui/SetupWizard.h"
#include "ui/StudentWindow.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QMessageBox>
#include <QSharedMemory>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleFactory>
#include <QSystemTrayIcon>
#include <QSysInfo>
#include <QTextStream>
#include <QTimer>

#ifdef Q_OS_WIN
#  include <windows.h>
#endif

namespace {

QFile* g_logFile = nullptr;

void installLogger()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(dir);
    const QString path = dir + QStringLiteral("/optimuslock.log");

    QFile f(path);
    if (f.exists() && f.size() > qint64(5) * 1024 * 1024) {
        QFile::remove(path + QStringLiteral(".old"));
        QFile::rename(path, path + QStringLiteral(".old"));
    }

    g_logFile = new QFile(path);
    if (!g_logFile->open(QIODevice::Append | QIODevice::Text)) {
        delete g_logFile;
        g_logFile = nullptr;
    }
}

void messageHandler(QtMsgType type, const QMessageLogContext&, const QString& msg)
{
    const char* level = "INF";
    switch (type) {
    case QtDebugMsg:    level = "DBG"; break;
    case QtInfoMsg:     level = "INF"; break;
    case QtWarningMsg:  level = "WRN"; break;
    case QtCriticalMsg: level = "ERR"; break;
    case QtFatalMsg:    level = "CRT"; break;
    }

    const QString line = QStringLiteral("%1 [%2] %3")
                             .arg(QDateTime::currentDateTime().toString(Qt::ISODate),
                                  QLatin1String(level), msg);

    if (g_logFile) {
        QTextStream ts(g_logFile);
        ts << line << QLatin1Char('\n');
        ts.flush();
    }
#ifdef Q_OS_WIN
    OutputDebugStringW((line + QLatin1Char('\n')).toStdWString().c_str());
#else
    fprintf(stderr, "%s\n", line.toLocal8Bit().constData());
#endif
}

#ifdef Q_OS_WIN
void enableDpiAwareness()
{
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        using SetCtxFn = BOOL(WINAPI*)(HANDLE);
        if (auto fn = reinterpret_cast<SetCtxFn>(
                GetProcAddress(user32, "SetProcessDpiAwarenessContext")))
            fn(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4))); // PER_MONITOR_AWARE_V2
    }
}
#endif

QString globalStyleSheet()
{
    return QStringLiteral(R"(
        QWidget { font-size: 13px; }
        QPushButton {
            padding: 6px 14px; border-radius: 6px; background: #2563eb;
            color: white; border: none;
        }
        QPushButton:hover { background: #1d4ed8; }
        QPushButton:disabled { background: #cbd5e1; color: #64748b; }
        QPushButton:checkable:checked { background: #16a34a; }
        QToolButton {
            padding: 6px 10px; border-radius: 6px; background: #f1f5f9;
            border: 1px solid #e2e8f0; color: #0f172a;
        }
        QToolButton:hover { background: #e2e8f0; }
        QToolButton:checked { background: #16a34a; color: white; border-color: #16a34a; }
        QToolBar { spacing: 6px; border: none; }
        QLineEdit, QComboBox {
            padding: 6px 8px; border: 1px solid #cbd5e1; border-radius: 6px;
            background: white;
        }
        QLineEdit:focus { border: 1px solid #2563eb; }
        QTableWidget {
            gridline-color: #e2e8f0; background: white;
            alternate-background-color: #f8fafc;
            border: 1px solid #e2e8f0; border-radius: 6px;
        }
        QHeaderView::section {
            background: #f1f5f9; padding: 6px; border: none;
            border-right: 1px solid #e2e8f0; border-bottom: 1px solid #e2e8f0;
            font-weight: bold;
        }
        QGroupBox {
            font-weight: bold; border: 1px solid #e2e8f0; border-radius: 8px;
            margin-top: 12px; padding-top: 8px;
        }
        QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; }
        QTabWidget::pane { border: 1px solid #e2e8f0; border-radius: 6px; }
        QTabBar::tab {
            padding: 8px 16px; background: #f1f5f9; border: 1px solid #e2e8f0;
            border-bottom: none; border-top-left-radius: 6px; border-top-right-radius: 6px;
        }
        QTabBar::tab:selected { background: white; font-weight: bold; }
        QCheckBox { spacing: 8px; }
        QCheckBox::indicator { width: 18px; height: 18px; }
        QRadioButton::indicator { width: 18px; height: 18px; }
        #RoleCard { border: 2px solid #e2e8f0; border-radius: 12px; background: #f8fafc; }
        #LockScreen { background: #0f172a; }
        #LockTitle { color: white; font-size: 34px; font-weight: bold; }
        #LockSub { color: #93c5fd; font-size: 18px; }
        #LockMessage { color: #e2e8f0; font-size: 16px; }
        #LockTime { color: #64748b; font-size: 14px; }
        #LockHint { color: #94a3b8; font-size: 12px; }
        #SubtitleLabel { color: #64748b; }
        #HintLabel { color: #64748b; font-size: 12px; }
        #SummaryLabel { color: #334155; }
        QProgressBar { border: 1px solid #cbd5e1; border-radius: 6px; text-align: center; }
        QProgressBar::chunk { background: #2563eb; border-radius: 5px; }
    )");
}

} // namespace

int main(int argc, char* argv[])
{
#ifdef Q_OS_WIN
    enableDpiAwareness();
#endif
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName(QStringLiteral("OptimusLock"));
    QCoreApplication::setApplicationName(QStringLiteral("OptimusLock"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));

    installLogger();
    qInstallMessageHandler(messageHandler);

    // Tek örnek
    QSharedMemory guard(QStringLiteral("OptimusLock-single-instance"));
    if (guard.attach()) {
        QMessageBox::information(nullptr, QStringLiteral("OptimusLock"),
                                 QStringLiteral("OptimusLock zaten çalışıyor."));
        return 0;
    }
    if (!guard.create(1))
        qWarning() << "Tek örnek kilidi oluşturulamadı.";

    app.setWindowIcon(QIcon(QStringLiteral(":/icons/optimuslock.png")));
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    app.setStyleSheet(globalStyleSheet());

    qInfo() << "OptimusLock başlatıldı. OS:" << QSysInfo::prettyProductName();

    AppConfig cfg = AppConfig::load();
    if (!cfg.setupDone || !cfg.hasCloudConfig()) {
        // Sihirbaz kapanınca uygulama çıkmasın (öğretmen rolünde sonra geri açılır)
        app.setQuitOnLastWindowClosed(false);
        SetupWizard wizard;
        if (wizard.exec() != QDialog::Accepted) {
            qInfo() << "Kurulum tamamlanmadı, çıkış yapılıyor.";
            return 0;
        }
        cfg = wizard.resultConfig();
    }

    // Otomatik başlatma kaydını kendini onaracak şekilde tazele:
    // kaldırma programı Run girdisini sildiğinde ya da kayıt bozulduğunda
    // uygulama açılışta yeniden yazar (sihirbaz yalnızca ilk kurulur).
    if (cfg.autoStart) {
        QString err;
        if (!Platform::setAutoStart(true, &err))
            qWarning() << "Otomatik başlatma kaydı yenilenemedi:" << err;
    }

    Agent agent(cfg);
    agent.start();

    if (cfg.isTeacher()) {
        app.setQuitOnLastWindowClosed(true); // pencere kapanınca çıkış
        MainWindow window(&agent);
        window.show();
        return app.exec();
    }

    StudentWindow window(&agent);
    // Öğrenci modunda arayüz yok: sadece görev çubuğu simgesi (tepsi) ile
    // arka planda çalışır. Tepsi kullanılamıyorsa durum penceresi açılır.
    app.setQuitOnLastWindowClosed(false);
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        window.hide();
        QTimer::singleShot(800, &window, [&window] {
            if (auto* tray = window.findChild<QSystemTrayIcon*>())
                tray->showMessage(
                    QStringLiteral("OptimusLock"),
                    QStringLiteral("Arka planda çalışmaya devam ediyor."),
                    QSystemTrayIcon::Information, 3000);
        });
    } else {
        window.show();
    }
    return app.exec();
}
