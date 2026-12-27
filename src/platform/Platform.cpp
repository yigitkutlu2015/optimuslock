#include "Platform.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QSysInfo>

#include <atomic>

#ifdef Q_OS_WIN
#  include <windows.h>
#  include <tlhelp32.h>
#  include <shellapi.h>
#else
#  include <cerrno>
#  include <csignal>
#  include <cstring>
#  include <dirent.h>
#  include <unistd.h>
#  ifdef OL_HAVE_DBUS
#    include <QtDBus/QtDBus>
#  endif
#  ifdef OL_HAVE_X11
// X11 en sonda: X.h makroları (None, Always...) Qt başlıklarını bozar.
#    include <X11/Xlib.h>
#  endif
#endif

namespace {

const char* kBeginMark = "# BEGIN OptimusLock";
const char* kEndMark   = "# END OptimusLock";

QString hostsFilePath()
{
#ifdef Q_OS_WIN
    QString root = qEnvironmentVariable("SystemRoot");
    if (root.isEmpty())
        root = QStringLiteral("C:\\Windows");
    return root + QStringLiteral("/System32/drivers/etc/hosts");
#else
    return QStringLiteral("/etc/hosts");
#endif
}

// Uygulamanın kullanıcıya gösterilecek/çalıştırılacak yolu.
// AppImage içinde çalışırken applicationFilePath() geçici mount dizinini
// (/tmp/.mount_xxx) gösterir; açılış kaydı ve kısayollar AppImage dosyasını
// göstermelidir, aksi halde sonraki açılışta bozulur.
QString launchPath()
{
    const QString appImage = qEnvironmentVariable("APPIMAGE");
    if (!appImage.isEmpty())
        return appImage;
    return QCoreApplication::applicationFilePath();
}

QString readFileText(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(f.readAll());
}

QString stripBlockSection(QString content)
{
    const QString begin = QString::fromLatin1(kBeginMark);
    const QString end = QString::fromLatin1(kEndMark);
    const int b = content.indexOf(begin);
    if (b < 0)
        return content;
    const int e = content.indexOf(end, b);
    if (e < 0)
        return content.left(b);
    int start = b;
    while (start > 0 && (content.at(start - 1) == QLatin1Char('\n') || content.at(start - 1) == QLatin1Char('\r')))
        --start;
    int stop = e + end.size();
    while (stop < content.size() && (content.at(stop) == QLatin1Char('\n') || content.at(stop) == QLatin1Char('\r')))
        ++stop;
    return content.left(start) + content.mid(stop);
}

QString buildBlockSection(QStringList domains)
{
    QStringList normalized;
    for (QString d : domains) {
        d = d.trimmed().toLower();
        if (d.startsWith(QLatin1String("*.")))
            d = d.mid(2);
        if (d.isEmpty())
            continue;
        normalized << d;
        if (!d.startsWith(QLatin1String("www.")))
            normalized << QStringLiteral("www.") + d;
    }
    normalized.removeDuplicates();
    normalized.sort();

    QString out = QString::fromLatin1(kBeginMark) + QLatin1Char('\n');
    for (const QString& d : normalized)
        out += QStringLiteral("127.0.0.1 ") + d + QLatin1Char('\n');
    out += QString::fromLatin1(kEndMark) + QLatin1Char('\n');
    return out;
}

// hosts içeriğini yazar; yetki yoksa yükseltilmiş yardımcı ile dener.
bool writeHostsFile(const QString& content, QString* error)
{
    const QString path = hostsFilePath();

    // 1) doğrudan yaz (yeterli yetki varsa)
    {
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            const QByteArray data = content.toUtf8();
            if (f.write(data) == data.size()) {
                f.close();
                Platform::flushDns();
                return true;
            }
        }
    }

    // 2) yükseltilmiş yardımcı
    const QString tmpDir = QDir::temp().filePath(QStringLiteral("optimuslock"));
    QDir().mkpath(tmpDir);
    const QString tmpFile = QDir(tmpDir).filePath(QStringLiteral("hosts.new"));
    {
        QFile f(tmpFile);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            if (error)
                *error = QStringLiteral("Geçici dosya yazılamadı: %1").arg(tmpFile);
            return false;
        }
        f.write(content.toUtf8());
        f.close();
    }

#ifdef Q_OS_WIN
    const QString batPath = QDir(tmpDir).filePath(QStringLiteral("apply.bat"));
    {
        QFile bat(batPath);
        if (!bat.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            if (error)
                *error = QStringLiteral("Yardımcı betik yazılamadı.");
            return false;
        }
        bat.write("@echo off\r\n");
        bat.write(QStringLiteral("copy /y \"%1\" \"%2\" >nul\r\n").arg(tmpFile, path).toUtf8());
        bat.write("ipconfig /flushdns >nul 2>&1\r\n");
        bat.write("exit /b %ERRORLEVEL%\r\n");
        bat.close();
    }

    const std::wstring params = QStringLiteral("/c \"%1\"").arg(batPath).toStdWString();
    const std::wstring file = QStringLiteral("cmd.exe").toStdWString();
    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    sei.lpVerb = L"runas";
    sei.lpFile = file.c_str();
    sei.lpParameters = params.c_str();
    sei.nShow = SW_HIDE;

    if (!ShellExecuteExW(&sei)) {
        if (error)
            *error = QStringLiteral("Yönetici yetkisi gerekiyor (UAC iptal edildi).");
        QFile::remove(tmpFile);
        QFile::remove(batPath);
        return false;
    }
    DWORD exitCode = 1;
    if (sei.hProcess) {
        WaitForSingleObject(sei.hProcess, 60000);
        GetExitCodeProcess(sei.hProcess, &exitCode);
        CloseHandle(sei.hProcess);
    }
    QFile::remove(tmpFile);
    QFile::remove(batPath);
    if (exitCode != 0) {
        if (error)
            *error = QStringLiteral("hosts dosyası yazılamadı (yönetici yetkisi gerekli).");
        return false;
    }
    Platform::flushDns();
    return true;
#else
    QProcess p;
    p.start(QStringLiteral("pkexec"), {QStringLiteral("cp"), tmpFile, QStringLiteral("/etc/hosts")});
    if (!p.waitForStarted(10000)) {
        if (error)
            *error = QStringLiteral("pkexec bulunamadı; kök yetkisi gerekli.");
        QFile::remove(tmpFile);
        return false;
    }
    if (!p.waitForFinished(60000) || p.exitCode() != 0) {
        if (error)
            *error = QStringLiteral("hosts dosyası kopyalanamadı (kök yetkisi gerekli).");
        QFile::remove(tmpFile);
        return false;
    }
    QFile::remove(tmpFile);
    Platform::flushDns();
    return true;
#endif
}

#ifdef Q_OS_WIN
std::atomic<bool> g_blockKeys{false};
HHOOK g_keyboardHook = nullptr;

// MinGW başlıklarında bulunmayan tanımlar
#ifndef VK_SLEEP
#  define VK_SLEEP 0x5F
#endif
#ifndef VK_POWER
#  define VK_POWER 0x80
#endif

// KBDLLSTRUCT düzeni (Win32)
struct OlKbdLlHook {
    DWORD vkCode;
    DWORD scanCode;
    DWORD flags;
    DWORD time;
    ULONG_PTR dwExtraInfo;
};

LRESULT CALLBACK lowLevelKeyboardProc(int code, WPARAM wParam, LPARAM lParam)
{
    if (code == HC_ACTION && g_blockKeys.load(std::memory_order_relaxed)) {
        const auto* kb = reinterpret_cast<const OlKbdLlHook*>(lParam);
        const bool isDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
        if (isDown) {
            const DWORD vk = kb->vkCode;
            const bool alt = (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
            const bool ctrl = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
            const bool shift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

            bool block = false;
            switch (vk) {
            case VK_LWIN:
            case VK_RWIN:                      // Windows tuşu
                block = true;
                break;
            case VK_F4:
                block = alt;                   // Alt+F4
                break;
            case VK_TAB:
                block = alt;                   // Alt+Tab
                break;
            case VK_ESCAPE:
                block = ctrl && shift;         // Ctrl+Shift+Esc -> Görev Yöneticisi
                break;
            case VK_DELETE:
                block = ctrl && alt;           // Ctrl+Alt+Del
                break;
            case VK_END:
                block = ctrl && alt;           // Ctrl+Alt+End
                break;
            case VK_POWER:
            case VK_SLEEP:                     // Güç/uyku tuşları
                block = true;
                break;
            default:
                break;
            }
            if (block)
                return 1;
        }
    }
    return CallNextHookEx(g_keyboardHook, code, wParam, lParam);
}
#endif

#if defined(OL_HAVE_X11) && QT_CONFIG(xcb)
Display* x11Display()
{
    auto* app = qGuiApp;
    auto* x11 = app ? app->nativeInterface<QNativeInterface::QX11Application>() : nullptr;
    return x11 ? x11->display() : nullptr;
}
#endif

#ifdef OL_HAVE_DBUS
std::unique_ptr<QDBusUnixFileDescriptor> g_powerInhibitFd;
#endif

} // namespace

namespace Platform {

QString computerName()
{
    QString name = QSysInfo::machineHostName();
    if (name.isEmpty())
        name = QStringLiteral("Bilgisayar");
    return name;
}

QString osDescription()
{
    return QSysInfo::prettyProductName();
}

QString localIp()
{
    const auto addrs = QNetworkInterface::allAddresses();
    for (const QHostAddress& a : addrs) {
        if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback() && !a.isLinkLocal())
            return a.toString();
    }
    return {};
}

QList<ProcessInfo> runningProcesses()
{
    QList<ProcessInfo> out;
#ifdef Q_OS_WIN
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE)
        return out;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            ProcessInfo pi;
            pi.pid = static_cast<qint64>(pe.th32ProcessID);
            pi.name = QString::fromWCharArray(pe.szExeFile);
            out.append(pi);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
#else
    DIR* dir = opendir("/proc");
    if (!dir)
        return out;
    while (struct dirent* entry = readdir(dir)) {
        const char* d = entry->d_name;
        if (!d || d[0] < '0' || d[0] > '9')
            continue;
        bool ok = false;
        const qint64 pid = QString::fromLatin1(d).toLongLong(&ok);
        if (!ok || pid <= 0)
            continue;

        QString name;
        QFile cmdline(QStringLiteral("/proc/%1/cmdline").arg(pid));
        if (cmdline.open(QIODevice::ReadOnly)) {
            const QByteArray raw = cmdline.readAll();
            cmdline.close();
            const int nul = raw.indexOf('\0');
            const QString first = QString::fromUtf8(nul >= 0 ? raw.left(nul) : raw).trimmed();
            if (!first.isEmpty())
                name = QFileInfo(first).fileName();
        }
        if (name.isEmpty()) {
            QFile comm(QStringLiteral("/proc/%1/comm").arg(pid));
            if (comm.open(QIODevice::ReadOnly)) {
                name = QString::fromUtf8(comm.readAll()).trimmed();
                comm.close();
            }
        }
        if (name.isEmpty())
            continue;
        out.append({pid, name});
    }
    closedir(dir);
#endif
    return out;
}

bool killProcess(qint64 pid, QString* error)
{
#ifdef Q_OS_WIN
    HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
    if (!h) {
        if (error)
            *error = QStringLiteral("İşlem açılamadı (pid %1)").arg(pid);
        return false;
    }
    const BOOL ok = TerminateProcess(h, 0);
    const DWORD code = GetLastError();
    CloseHandle(h);
    if (!ok) {
        if (error)
            *error = QStringLiteral("İşlem sonlandırılamadı (pid %1, hata %2)").arg(pid).arg(code);
        return false;
    }
    return true;
#else
    if (::kill(static_cast<pid_t>(pid), SIGKILL) != 0) {
        if (error)
            *error = QStringLiteral("kill(%1) başarısız: %2").arg(pid).arg(QString::fromLocal8Bit(std::strerror(errno)));
        return false;
    }
    return true;
#endif
}

bool applyWebBlock(const QStringList& domains, QString* error)
{
    if (domains.isEmpty())
        return clearWebBlock(error);
    QString content = readFileText(hostsFilePath());
    if (content.isEmpty()) {
        // dosya okunamadı (yetki) — en azından bölümle oluştur
        content = QStringLiteral("\n");
    }
    content = stripBlockSection(content);
    if (!content.endsWith(QLatin1Char('\n')))
        content += QLatin1Char('\n');
    content += buildBlockSection(domains);
    return writeHostsFile(content, error);
}

bool clearWebBlock(QString* error)
{
    const QString path = hostsFilePath();
    QString content = readFileText(path);
    if (content.isEmpty() && !QFile::exists(path)) {
        if (error)
            *error = QStringLiteral("hosts dosyası bulunamadı.");
        return false;
    }
    const QString stripped = stripBlockSection(content);
    if (stripped == content) {
        // zaten temiz
        return true;
    }
    return writeHostsFile(stripped, error);
}

void flushDns()
{
#ifdef Q_OS_WIN
    QProcess::startDetached(QStringLiteral("ipconfig"), {QStringLiteral("/flushdns")});
#else
    QProcess::startDetached(QStringLiteral("resolvectl"), {QStringLiteral("flush-caches")});
#endif
}

bool setTaskGuard(bool enabled, QString* error)
{
#ifdef Q_OS_WIN
    QSettings s(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\System"),
                QSettings::NativeFormat);
    if (enabled)
        s.setValue(QStringLiteral("DisableTaskMgr"), 1);
    else
        s.remove(QStringLiteral("DisableTaskMgr"));
    s.sync();
    if (s.status() != QSettings::NoError) {
        if (error)
            *error = QStringLiteral("Kayıt defterine yazılamadı.");
        return false;
    }
    return true;
#else
    // Görev yöneticisi benzeri araçları anında kapatmak AppBlocker tarafından yapılır;
    // burada kendi sürecimizi korumak için sinyalleri yok sayıyoruz.
    static const int sigs[] = {SIGTERM, SIGINT, SIGHUP, SIGQUIT};
    for (int sig : sigs)
        ::signal(sig, enabled ? SIG_IGN : SIG_DFL);
    Q_UNUSED(error)
    return true;
#endif
}

void setKeyBlocking(bool enabled)
{
#ifdef Q_OS_WIN
    g_blockKeys.store(enabled);
    if (enabled) {
        if (!g_keyboardHook)
            g_keyboardHook = SetWindowsHookExW(WH_KEYBOARD_LL, lowLevelKeyboardProc,
                                               GetModuleHandleW(nullptr), 0);
    } else {
        if (g_keyboardHook) {
            UnhookWindowsHookEx(g_keyboardHook);
            g_keyboardHook = nullptr;
        }
    }
#else
    Q_UNUSED(enabled)
#endif
}

bool grabKeyboard(quintptr windowId, QString* error)
{
#if defined(OL_HAVE_X11) && QT_CONFIG(xcb)
    Display* disp = x11Display();
    if (!disp) {
        if (error)
            *error = QStringLiteral("X11 arayüzü yok (Wayland oturumu olabilir).");
        return false;
    }
    const int rc = XGrabKeyboard(disp, static_cast<Window>(windowId), false,
                                 GrabModeAsync, GrabModeAsync, CurrentTime);
    if (rc != GrabSuccess) {
        if (error)
            *error = QStringLiteral("Klavye yakalanamadı (kod %1).").arg(rc);
        return false;
    }
    return true;
#else
    Q_UNUSED(windowId)
    if (error)
        *error = QStringLiteral("Bu yapıda X11 klavye yakalama desteği yok.");
    return false;
#endif
}

void releaseKeyboard()
{
#if defined(OL_HAVE_X11) && QT_CONFIG(xcb)
    if (Display* disp = x11Display())
        XUngrabKeyboard(disp, CurrentTime);
#endif
}

bool setPowerInhibit(bool enable, QString* error)
{
#ifdef OL_HAVE_DBUS
    if (!enable) {
        g_powerInhibitFd.reset();
        return true;
    }
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        if (error)
            *error = QStringLiteral("D-Bus oturum bağlantısı yok.");
        return false;
    }
    QDBusInterface iface(QStringLiteral("org.freedesktop.login1"),
                         QStringLiteral("/org/freedesktop/login1"),
                         QStringLiteral("org.freedesktop.login1.Manager"), bus);
    const QDBusReply<QDBusUnixFileDescriptor> reply = iface.call(
        QStringLiteral("Inhibit"),
        QStringLiteral("shutdown:sleep:handle-power-key:handle-suspend-key:handle-hibernate-key"),
        QStringLiteral("OptimusLock"),
        QStringLiteral("Ekran kilitli"),
        QStringLiteral("block"));
    if (!reply.isValid()) {
        if (error)
            *error = reply.error().message();
        return false;
    }
    g_powerInhibitFd.reset(new QDBusUnixFileDescriptor(reply.value()));
    return true;
#else
    Q_UNUSED(error)
    if (enable)
        return false; // D-Bus yoksa kapatma engeli kurulamaz
    return true;
#endif
}

void setLockdownPolicies(bool enable)
{
#ifdef Q_OS_WIN
    QSettings explorer(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer"),
                       QSettings::NativeFormat);
    if (enable)
        explorer.setValue(QStringLiteral("NoClose"), 1);
    else
        explorer.remove(QStringLiteral("NoClose"));
    explorer.sync();
#else
    Q_UNUSED(enable)
#endif
}

bool setAutoStart(bool enable, QString* error)
{
#ifdef Q_OS_WIN
    QSettings run(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run"),
                  QSettings::NativeFormat);
    if (enable)
        run.setValue(QStringLiteral("OptimusLock"),
                     QStringLiteral("\"%1\"").arg(QCoreApplication::applicationFilePath()));
    else
        run.remove(QStringLiteral("OptimusLock"));
    run.sync();
    if (run.status() != QSettings::NoError) {
        if (error)
            *error = QStringLiteral("Kayıt defterine yazılamadı.");
        return false;
    }
    return true;
#else
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation)
                        + QStringLiteral("/autostart");
    QDir().mkpath(dir);
    const QString path = dir + QStringLiteral("/optimuslock.desktop");
    if (!enable) {
        QFile::remove(path);
        return true;
    }
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error)
            *error = QStringLiteral("Autostart dosyası yazılamadı: %1").arg(path);
        return false;
    }
    f.write("[Desktop Entry]\nType=Application\nName=OptimusLock\n");
    f.write("Comment=Bilgisayar izleme, kilitleme ve engelleme ajansi\n");
    f.write(QStringLiteral("Exec=\"%1\"\n").arg(launchPath()).toUtf8());
    f.write("X-GNOME-Autostart-enabled=true\nNoDisplay=true\nHidden=false\n");
    f.close();
    return true;
#endif
}

bool createDesktopShortcut(QString* error)
{
    const QString desktop = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (desktop.isEmpty() || !QDir(desktop).exists()) {
        if (error)
            *error = QStringLiteral("Masaüstü klasörü bulunamadı.");
        return false;
    }
    const QString exe = launchPath();
    const QString icon = launchPath();

#ifdef Q_OS_WIN
    const QString lnkPath = desktop + QStringLiteral("/OptimusLock.lnk");

    // WScript.Shell COM nesnesiyle .lnk oluştur (ek bağımlılık yok)
    QString ps = QStringLiteral(
        "$s = (New-Object -ComObject WScript.Shell).CreateShortcut('%1'); "
        "$s.TargetPath = '%2'; "
        "$s.WorkingDirectory = '%3'; "
        "$s.IconLocation = '%4,0'; "
        "$s.Description = 'OptimusLock'; "
        "$s.Save()")
        .arg(lnkPath, exe, QFileInfo(exe).absolutePath(), icon);
    ps.replace(QLatin1Char('\''), QStringLiteral("''")); // PowerShell kaçış

    QProcess p;
    p.start(QStringLiteral("powershell"),
            {QStringLiteral("-NoProfile"), QStringLiteral("-NonInteractive"),
             QStringLiteral("-ExecutionPolicy"), QStringLiteral("Bypass"), QStringLiteral("-Command"),
             ps});
    if (!p.waitForFinished(15000) || p.exitCode() != 0) {
        if (error)
            *error = QStringLiteral("Masaüstü kısayolu oluşturulamadı: %1")
                         .arg(QString::fromLocal8Bit(p.readAllStandardError()).trimmed());
        return false;
    }
    if (!QFile::exists(lnkPath)) {
        if (error)
            *error = QStringLiteral("Kısayol dosyası oluşturulamadı.");
        return false;
    }
    return true;
#else
    const QString desktopPath = desktop + QStringLiteral("/OptimusLock.desktop");
    QFile f(desktopPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error)
            *error = QStringLiteral("Kısayol dosyası yazılamadı: %1").arg(desktopPath);
        return false;
    }
    f.write("[Desktop Entry]\nType=Application\nName=OptimusLock\n");
    f.write("Comment=Bilgisayar izleme, kilitleme ve engelleme\n");
    f.write(QStringLiteral("Exec=\"%1\"\n").arg(exe).toUtf8());
    f.write(QStringLiteral("Icon=%1\n").arg(icon).toUtf8());
    f.write("Terminal=false\nCategories=Utility;\n");
    f.close();
    QFile::setPermissions(desktopPath,
                          QFile::permissions(desktopPath)
                              | QFile::ExeOwner | QFile::ExeUser | QFile::ExeGroup);
    return true;
#endif
}

// Güç işlemleri -------------------------------------------------------------
bool shutdownComputer(QString* error)
{
#ifdef Q_OS_WIN
    if (!QProcess::startDetached(QStringLiteral("shutdown"),
                                 {QStringLiteral("/s"), QStringLiteral("/t"),
                                  QStringLiteral("5")})) {
        if (error)
            *error = QStringLiteral("Kapatma komutu başlatılamadı.");
        return false;
    }
    return true;
#else
    if (QProcess::startDetached(QStringLiteral("systemctl"), {QStringLiteral("poweroff")}))
        return true;
    if (QProcess::startDetached(QStringLiteral("shutdown"),
                                {QStringLiteral("-h"), QStringLiteral("now")}))
        return true;
    if (error)
        *error = QStringLiteral("Kapatma komutu çalıştırılamadı.");
    return false;
#endif
}

bool restartComputer(QString* error)
{
#ifdef Q_OS_WIN
    if (!QProcess::startDetached(QStringLiteral("shutdown"),
                                 {QStringLiteral("/r"), QStringLiteral("/t"),
                                  QStringLiteral("5")})) {
        if (error)
            *error = QStringLiteral("Yeniden başlatma komutu başlatılamadı.");
        return false;
    }
    return true;
#else
    if (QProcess::startDetached(QStringLiteral("systemctl"), {QStringLiteral("reboot")}))
        return true;
    if (QProcess::startDetached(QStringLiteral("shutdown"),
                                {QStringLiteral("-r"), QStringLiteral("now")}))
        return true;
    if (error)
        *error = QStringLiteral("Yeniden başlatma komutu çalıştırılamadı.");
    return false;
#endif
}

bool logoffUser(QString* error)
{
#ifdef Q_OS_WIN
    if (!QProcess::startDetached(QStringLiteral("shutdown"), {QStringLiteral("/l")})) {
        if (error)
            *error = QStringLiteral("Oturum kapatma komutu başlatılamadı.");
        return false;
    }
    return true;
#else
    const QString user = qEnvironmentVariable("USER");
    if (!user.isEmpty() && QProcess::startDetached(QStringLiteral("loginctl"),
                                                   {QStringLiteral("terminate-user"), user}))
        return true;
    if (QProcess::startDetached(QStringLiteral("pkill"),
                                {QStringLiteral("-KILL"), QStringLiteral("-u"),
                                 QString::number(getuid())}))
        return true;
    if (error)
        *error = QStringLiteral("Oturum kapatılamadı.");
    return false;
#endif
}

// Ses -----------------------------------------------------------------------
#ifdef Q_OS_WIN
// Windows: medya tuşları (ses aç/kıs/ses kes) en güvenilir yoldur;
// user32 zaten bağlıdır, ses aygıtından bağımsız çalışır.
void sendMediaKey(DWORD vk)
{
    keybd_event(static_cast<BYTE>(vk), 0, 0, 0);
    keybd_event(static_cast<BYTE>(vk), 0, KEYEVENTF_KEYUP, 0);
    Sleep(30);
}
#endif

bool volumeStep(int deltaPercent, QString* error)
{
    deltaPercent = qBound(-100, deltaPercent, 100);
    if (deltaPercent == 0)
        return true;
#ifdef Q_OS_WIN
    const DWORD vk = deltaPercent > 0 ? VK_VOLUME_UP : VK_VOLUME_DOWN;
    const int presses = qMax(1, qAbs(deltaPercent) / 2);
    for (int i = 0; i < presses; ++i)
        sendMediaKey(vk);
    return true;
#else
    const QString arg = QString::number(qAbs(deltaPercent)) + QLatin1String("%")
                        + (deltaPercent >= 0 ? QLatin1String("+") : QLatin1String("-"));
    {
        QProcess p;
        p.start(QStringLiteral("amixer"),
                {QStringLiteral("-q"), QStringLiteral("set"), QStringLiteral("Master"), arg});
        if (p.waitForFinished(3000) && p.exitCode() == 0)
            return true;
    }
    {
        QProcess p;
        p.start(QStringLiteral("pactl"),
                {QStringLiteral("set-sink-volume"), QStringLiteral("@DEFAULT_SINK@"), arg});
        if (p.waitForFinished(3000) && p.exitCode() == 0)
            return true;
    }
    if (error)
        *error = QStringLiteral("Ses düzeyi değiştirilemedi (amixer/pactl yok).");
    return false;
#endif
}

bool setMute(bool mute, QString* error)
{
#ifdef Q_OS_WIN
    Q_UNUSED(mute) // Windows'ta tuş durumu değiştirir; arayüz "kes/aç" olarak kullanılır
    sendMediaKey(VK_VOLUME_MUTE);
    return true;
#else
    const QStringList onOff = {QStringLiteral("-q"), QStringLiteral("set"),
                               QStringLiteral("Master"),
                               mute ? QStringLiteral("mute") : QStringLiteral("unmute")};
    {
        QProcess p;
        p.start(QStringLiteral("amixer"), onOff);
        if (p.waitForFinished(3000) && p.exitCode() == 0)
            return true;
    }
    {
        QProcess p;
        p.start(QStringLiteral("pactl"),
                {QStringLiteral("set-sink-mute"), QStringLiteral("@DEFAULT_SINK@"),
                 mute ? QStringLiteral("1") : QStringLiteral("0")});
        if (p.waitForFinished(3000) && p.exitCode() == 0)
            return true;
    }
    if (error)
        *error = QStringLiteral("Ses kesilemedi (amixer/pactl yok).");
    return false;
#endif
}

} // namespace Platform
