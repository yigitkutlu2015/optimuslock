#include "platform/RemoteInput.h"

#include <QHash>
#include <QVector>

#ifdef Q_OS_WIN
#  include <windows.h>
#else
#  include <dlfcn.h>
#  include <cstdint>
#endif

namespace {

#ifdef Q_OS_WIN

// ---------------------------------------------------------------- Windows

// Qt modifier değerleri (qnamespace.h) — windows.h ile çakışmasın diye sabit
constexpr quint32 kShift = 0x02000000;
constexpr quint32 kCtrl = 0x04000000;
constexpr quint32 kAlt = 0x08000000;
constexpr quint32 kMeta = 0x10000000;

QString sendInputs(INPUT* inputs, UINT count)
{
    if (SendInput(count, inputs, sizeof(INPUT)) != count)
        return QStringLiteral("Girdi gönderilemedi (SendInput: %1)")
            .arg(GetLastError());
    return {};
}

// Ekran oranı (0..1) → mutlak imleç koordinatı (0..65535, sanal masaüstü)
void toAbsolute(double nx, double ny, LONG& dx, LONG& dy)
{
    if (nx < 0) nx = 0;
    if (nx > 1) nx = 1;
    if (ny < 0) ny = 0;
    if (ny > 1) ny = 1;
    dx = static_cast<LONG>(nx * 65535.0);
    dy = static_cast<LONG>(ny * 65535.0);
}

INPUT mouseInput(DWORD flags, LONG dx, LONG dy, DWORD data = 0)
{
    INPUT in{};
    in.type = INPUT_MOUSE;
    in.mi.dx = dx;
    in.mi.dy = dy;
    in.mi.mouseData = data;
    in.mi.dwFlags = flags;
    return in;
}

INPUT keyInput(WORD vk, DWORD flags)
{
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = vk;
    in.ki.dwFlags = flags;
    return in;
}

// Qt tuş adı → Windows sanal tuş kodu (0 = bulunamadı)
WORD virtualKeyFor(const QString& name)
{
    static const QHash<QString, WORD> table = {
        {QStringLiteral("Return"), VK_RETURN},      {QStringLiteral("Enter"), VK_RETURN},
        {QStringLiteral("Escape"), VK_ESCAPE},      {QStringLiteral("Esc"), VK_ESCAPE},
        {QStringLiteral("Tab"), VK_TAB},            {QStringLiteral("Backspace"), VK_BACK},
        {QStringLiteral("Delete"), VK_DELETE},      {QStringLiteral("Insert"), VK_INSERT},
        {QStringLiteral("Home"), VK_HOME},          {QStringLiteral("End"), VK_END},
        {QStringLiteral("Page Up"), VK_PRIOR},      {QStringLiteral("Page Down"), VK_NEXT},
        {QStringLiteral("Up"), VK_UP},              {QStringLiteral("Down"), VK_DOWN},
        {QStringLiteral("Left"), VK_LEFT},          {QStringLiteral("Right"), VK_RIGHT},
        {QStringLiteral("Space"), VK_SPACE},        {QStringLiteral("Print Screen"), VK_SNAPSHOT},
        {QStringLiteral("Scroll Lock"), VK_SCROLL}, {QStringLiteral("Pause"), VK_PAUSE},
        {QStringLiteral("Caps Lock"), VK_CAPITAL},  {QStringLiteral("Num Lock"), VK_NUMLOCK},
        {QStringLiteral("Menu"), VK_APPS},          {QStringLiteral("Shift"), VK_SHIFT},
        {QStringLiteral("Control"), VK_CONTROL},    {QStringLiteral("Alt"), VK_MENU},
        {QStringLiteral("Meta"), VK_LWIN},
    };
    const auto it = table.constFind(name);
    if (it != table.constEnd())
        return it.value();

    // F1..F24
    if (name.size() >= 2 && name.at(0) == QLatin1Char('F')) {
        bool ok = false;
        const int n = name.mid(1).toInt(&ok);
        if (ok && n >= 1 && n <= 24)
            return static_cast<WORD>(VK_F1 + (n - 1));
    }
    // Tek karakter (Türkçe karakterler dahil) — klavye düzeninden
    if (name.size() == 1) {
        const SHORT vk = VkKeyScanW(name.at(0).unicode());
        if (vk != -1)
            return static_cast<WORD>(vk & 0xff);
    }
    return 0;
}

QVector<WORD> modifierKeys(quint32 mods)
{
    QVector<WORD> v;
    if (mods & kShift) v.append(VK_SHIFT);
    if (mods & kCtrl) v.append(VK_CONTROL);
    if (mods & kAlt) v.append(VK_MENU);
    if (mods & kMeta) v.append(VK_LWIN);
    return v;
}

#endif // Q_OS_WIN

#ifndef Q_OS_WIN

// ----------------------------------------------------------------- Linux

using XDisplay = struct _XDisplay;
using XKeyCode = unsigned char;
using XKeySym = unsigned long;
using XWindow = unsigned long;
using XBool = int;

struct XApi {
    void* x11 = nullptr;
    void* xtst = nullptr;
    XDisplay* (*openDisplay)(const char*) = nullptr;
    int (*closeDisplay)(XDisplay*) = nullptr;
    int (*defaultScreen)(XDisplay*) = nullptr;
    XWindow (*rootWindow)(XDisplay*, int) = nullptr;
    int (*displayWidth)(XDisplay*, int) = nullptr;
    int (*displayHeight)(XDisplay*, int) = nullptr;
    int (*flush)(XDisplay*) = nullptr;
    XKeySym (*stringToKeysym)(const char*) = nullptr;
    XKeyCode (*keysymToKeycode)(XDisplay*, XKeySym) = nullptr;
    XBool (*fakeKeyEvent)(XDisplay*, unsigned int, XBool, unsigned long) = nullptr;
    XBool (*fakeButtonEvent)(XDisplay*, unsigned int, XBool, unsigned long) = nullptr;
    XBool (*fakeMotionEvent)(XDisplay*, int, int, int, unsigned long) = nullptr;
    bool ok = false;
    QString backend = QStringLiteral("Yok");
};

XApi& api()
{
    static XApi a = [] {
        XApi x;
        x.x11 = dlopen("libX11.so.6", RTLD_LAZY | RTLD_GLOBAL);
        x.xtst = dlopen("libXtst.so.6", RTLD_LAZY | RTLD_GLOBAL);
        if (!x.x11 || !x.xtst) {
            x.backend = QStringLiteral("Yok (libX11/libXtst yok)");
            return x;
        }
        auto sym = [](void* lib, const char* n) -> void* {
            return lib ? dlsym(lib, n) : nullptr;
        };
        x.openDisplay =
            reinterpret_cast<XDisplay* (*)(const char*)>(sym(x.x11, "XOpenDisplay"));
        x.closeDisplay = reinterpret_cast<int (*)(XDisplay*)>(sym(x.x11, "XCloseDisplay"));
        x.defaultScreen = reinterpret_cast<int (*)(XDisplay*)>(sym(x.x11, "XDefaultScreen"));
        x.rootWindow = reinterpret_cast<XWindow (*)(XDisplay*, int)>(sym(x.x11, "XRootWindow"));
        x.displayWidth = reinterpret_cast<int (*)(XDisplay*, int)>(sym(x.x11, "XDisplayWidth"));
        x.displayHeight = reinterpret_cast<int (*)(XDisplay*, int)>(sym(x.x11, "XDisplayHeight"));
        x.flush = reinterpret_cast<int (*)(XDisplay*)>(sym(x.x11, "XFlush"));
        x.stringToKeysym =
            reinterpret_cast<XKeySym (*)(const char*)>(sym(x.x11, "XStringToKeysym"));
        x.keysymToKeycode =
            reinterpret_cast<XKeyCode (*)(XDisplay*, XKeySym)>(sym(x.x11, "XKeysymToKeycode"));
        x.fakeKeyEvent =
            reinterpret_cast<XBool (*)(XDisplay*, unsigned int, XBool, unsigned long)>(
                sym(x.xtst, "XTestFakeKeyEvent"));
        x.fakeButtonEvent =
            reinterpret_cast<XBool (*)(XDisplay*, unsigned int, XBool, unsigned long)>(
                sym(x.xtst, "XTestFakeButtonEvent"));
        x.fakeMotionEvent =
            reinterpret_cast<XBool (*)(XDisplay*, int, int, int, unsigned long)>(
                sym(x.xtst, "XTestFakeMotionEvent"));
        if (!x.openDisplay || !x.defaultScreen || !x.rootWindow || !x.displayWidth
            || !x.displayHeight || !x.flush || !x.stringToKeysym || !x.keysymToKeycode
            || !x.fakeKeyEvent || !x.fakeButtonEvent || !x.fakeMotionEvent) {
            x.backend = QStringLiteral("Yok (XTest sembolleri eksik)");
            return x;
        }
        // Ekran açılabiliyor mu? (Wayland + XWayland yoksa başarısız)
        XDisplay* dpy = x.openDisplay(nullptr);
        if (!dpy) {
            x.backend = QStringLiteral("Yok (X11 ekranı açılamadı)");
            return x;
        }
        x.closeDisplay(dpy);
        x.ok = true;
        x.backend = QStringLiteral("X11 / XTest");
        return x;
    }();
    return a;
}

// Qt tuş adı → X11 keysym adı (boş = karakter yoluna geçilecek)
QString keysymNameFor(const QString& name)
{
    static const QHash<QString, QString> table = {
        {QStringLiteral("Return"), QStringLiteral("Return")},
        {QStringLiteral("Enter"), QStringLiteral("Return")},
        {QStringLiteral("Escape"), QStringLiteral("Escape")},
        {QStringLiteral("Esc"), QStringLiteral("Escape")},
        {QStringLiteral("Tab"), QStringLiteral("Tab")},
        {QStringLiteral("Backspace"), QStringLiteral("BackSpace")},
        {QStringLiteral("Delete"), QStringLiteral("Delete")},
        {QStringLiteral("Insert"), QStringLiteral("Insert")},
        {QStringLiteral("Home"), QStringLiteral("Home")},
        {QStringLiteral("End"), QStringLiteral("End")},
        {QStringLiteral("Page Up"), QStringLiteral("Page_Up")},
        {QStringLiteral("Page Down"), QStringLiteral("Page_Down")},
        {QStringLiteral("Up"), QStringLiteral("Up")},
        {QStringLiteral("Down"), QStringLiteral("Down")},
        {QStringLiteral("Left"), QStringLiteral("Left")},
        {QStringLiteral("Right"), QStringLiteral("Right")},
        {QStringLiteral("Space"), QStringLiteral("space")},
        {QStringLiteral("Print Screen"), QStringLiteral("Print")},
        {QStringLiteral("Scroll Lock"), QStringLiteral("Scroll_Lock")},
        {QStringLiteral("Pause"), QStringLiteral("Pause")},
        {QStringLiteral("Caps Lock"), QStringLiteral("Caps_Lock")},
        {QStringLiteral("Num Lock"), QStringLiteral("Num_Lock")},
        {QStringLiteral("Menu"), QStringLiteral("Menu")},
        {QStringLiteral("Shift"), QStringLiteral("Shift_L")},
        {QStringLiteral("Control"), QStringLiteral("Control_L")},
        {QStringLiteral("Alt"), QStringLiteral("Alt_L")},
        {QStringLiteral("Meta"), QStringLiteral("Super_L")},
    };
    const auto it = table.constFind(name);
    if (it != table.constEnd())
        return it.value();
    if (name.size() >= 2 && name.at(0) == QLatin1Char('F')) {
        bool ok = false;
        const int n = name.mid(1).toInt(&ok);
        if (ok && n >= 1 && n <= 12)
            return name; // F1..F12 X11'de aynı adı taşır
    }
    if (name.size() == 1 && name.at(0).unicode() < 128)
        return name; // "a", "A", "1", "+" ...
    return {};
}

// Unicode karakter → keysym (01000000 | kod noktası)
unsigned long unicodeKeysym(QChar ch)
{
    return 0x01000000ul | static_cast<unsigned long>(ch.unicode());
}

struct XSession {
    XDisplay* dpy = nullptr;
    int scr = 0;
    explicit XSession()
    {
        XApi& a = api();
        if (a.ok)
            dpy = a.openDisplay(nullptr);
        if (dpy)
            scr = a.defaultScreen(dpy);
    }
    ~XSession()
    {
        if (dpy)
            api().closeDisplay(dpy);
    }
    operator XDisplay*() const { return dpy; }
};

QString xKey(quint32 mods, bool down, const QString& name, const QString& text)
{
    XApi& a = api();
    if (!a.ok)
        return QStringLiteral("Uzaktan girdi desteklenmiyor.");
    XSession s;
    if (!s.dpy)
        return QStringLiteral("X11 ekranı açılamadı.");

    XKeySym sym = 0;
    if (!text.isEmpty() && text.size() == 1 && text.at(0).unicode() >= 32
        && !(mods & 0x04000000) && !(mods & 0x08000000)) {
        sym = unicodeKeysym(text.at(0));
    } else {
        const QString ks = keysymNameFor(name);
        if (ks.isEmpty()) {
            if (name.size() == 1)
                sym = unicodeKeysym(name.at(0));
            else if (!text.isEmpty() && text.size() == 1)
                sym = unicodeKeysym(text.at(0));
        } else {
            sym = a.stringToKeysym(ks.toLatin1().constData());
        }
    }
    if (!sym)
        return QStringLiteral("Tuş tanınamadı: %1").arg(name);

    const XKeyCode code = a.keysymToKeycode(s.dpy, sym);
    if (!code)
        return QStringLiteral("Tuş klavye düzeninde yok: %1").arg(name);

    // Modifier'lar önce basılır (down) / sonra bırakılır (up)
    QVector<unsigned int> modsDown;
    if (mods & 0x02000000) modsDown.append(a.keysymToKeycode(s.dpy, a.stringToKeysym("Shift_L")));
    if (mods & 0x04000000) modsDown.append(a.keysymToKeycode(s.dpy, a.stringToKeysym("Control_L")));
    if (mods & 0x08000000) modsDown.append(a.keysymToKeycode(s.dpy, a.stringToKeysym("Alt_L")));
    if (mods & 0x10000000) modsDown.append(a.keysymToKeycode(s.dpy, a.stringToKeysym("Super_L")));

    if (down) {
        for (unsigned int c : modsDown)
            if (c) a.fakeKeyEvent(s.dpy, c, 1, 0);
        a.fakeKeyEvent(s.dpy, code, 1, 0);
    } else {
        a.fakeKeyEvent(s.dpy, code, 0, 0);
        for (int i = modsDown.size() - 1; i >= 0; --i)
            if (modsDown.at(i)) a.fakeKeyEvent(s.dpy, modsDown.at(i), 0, 0);
    }
    a.flush(s.dpy);
    return {};
}

#endif // !Q_OS_WIN

} // namespace

namespace RemoteInput {

bool available()
{
#ifdef Q_OS_WIN
    return true;
#else
    return api().ok;
#endif
}

QString backend()
{
#ifdef Q_OS_WIN
    return QStringLiteral("SendInput");
#else
    return api().backend;
#endif
}

QString move(double nx, double ny)
{
    if (nx < 0 || ny < 0)
        return {};
#ifdef Q_OS_WIN
    LONG dx = 0, dy = 0;
    toAbsolute(nx, ny, dx, dy);
    INPUT in = mouseInput(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK,
                          dx, dy);
    return sendInputs(&in, 1);
#else
    XApi& a = api();
    if (!a.ok)
        return QStringLiteral("Uzaktan girdi desteklenmiyor.");
    XSession s;
    if (!s.dpy)
        return QStringLiteral("X11 ekranı açılamadı.");
    if (nx < 0) nx = 0;
    if (nx > 1) nx = 1;
    if (ny < 0) ny = 0;
    if (ny > 1) ny = 1;
    const int w = a.displayWidth(s.dpy, s.scr);
    const int h = a.displayHeight(s.dpy, s.scr);
    a.fakeMotionEvent(s.dpy, s.scr, int(nx * (w - 1)), int(ny * (h - 1)), 0);
    a.flush(s.dpy);
    return {};
#endif
}

QString button(double nx, double ny, int button, bool down)
{
#ifdef Q_OS_WIN
    LONG dx = 0, dy = 0;
    toAbsolute(nx, ny, dx, dy);
    INPUT inputs[4];
    UINT n = 0;
    // Önce imleci taşı ki tıklama doğru yerde olsun (tekerlek için gerekmez)
    if (nx >= 0 && ny >= 0)
        inputs[n++] = mouseInput(
            MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK, dx, dy);
    DWORD flag = 0;
    switch (button) {
    case 1: flag = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP; break;
    case 2: flag = down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP; break;
    case 3: flag = down ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP; break;
    case 4:
        inputs[n++] = mouseInput(MOUSEEVENTF_WHEEL, 0, 0, WHEEL_DELTA);
        break;
    case 5:
        inputs[n++] = mouseInput(MOUSEEVENTF_WHEEL, 0, 0, static_cast<DWORD>(-WHEEL_DELTA));
        break;
    default: return QStringLiteral("Bilinmeyen fare tuşu: %1").arg(button);
    }
    if (flag)
        inputs[n++] = mouseInput(flag, dx, dy);
    return sendInputs(inputs, n);
#else
    XApi& a = api();
    if (!a.ok)
        return QStringLiteral("Uzaktan girdi desteklenmiyor.");
    XSession s;
    if (!s.dpy)
        return QStringLiteral("X11 ekranı açılamadı.");
    if (button == 4 || button == 5) {
        a.fakeButtonEvent(s.dpy, button, 1, 0);
        a.fakeButtonEvent(s.dpy, button, 0, 0);
    } else {
        if (nx >= 0 && ny >= 0)
            move(nx, ny);
        a.fakeButtonEvent(s.dpy, static_cast<unsigned int>(button), down ? 1 : 0, 0);
    }
    a.flush(s.dpy);
    return {};
#endif
}

QString key(const QString& name, const QString& text, quint32 mods, bool down)
{
#ifdef Q_OS_WIN
    const bool printable = !text.isEmpty() && text.size() == 1 && text.at(0).unicode() >= 32
                           && !(mods & kCtrl) && !(mods & kAlt);
    QVector<INPUT> inputs;
    if (printable) {
        INPUT in{};
        in.type = INPUT_KEYBOARD;
        in.ki.wScan = text.at(0).unicode();
        in.ki.dwFlags = KEYEVENTF_UNICODE | (down ? 0 : KEYEVENTF_KEYUP);
        inputs.append(in);
    } else {
        const WORD vk = virtualKeyFor(name.isEmpty() ? text : name);
        if (!vk)
            return QStringLiteral("Tuş tanılamadı: %1").arg(name);
        const QVector<WORD> modsDown = modifierKeys(mods);
        if (down) {
            for (WORD m : modsDown) inputs.append(keyInput(m, 0));
            inputs.append(keyInput(vk, 0));
        } else {
            inputs.append(keyInput(vk, KEYEVENTF_KEYUP));
            for (int i = modsDown.size() - 1; i >= 0; --i)
                inputs.append(keyInput(modsDown.at(i), KEYEVENTF_KEYUP));
        }
    }
    if (inputs.isEmpty())
        return {};
    return sendInputs(inputs.data(), UINT(inputs.size()));
#else
    return xKey(mods, down, name, text);
#endif
}

QString text(const QString& value)
{
    QString err;
    for (const QChar& ch : value) {
        if (ch == QLatin1Char('\n') || ch == QLatin1Char('\r')) {
            const QString e = key(QStringLiteral("Return"), QString(), 0, true);
            if (!e.isEmpty()) err = e;
            const QString e2 = key(QStringLiteral("Return"), QString(), 0, false);
            if (!e2.isEmpty()) err = e2;
            continue;
        }
        if (ch == QLatin1Char('\t')) {
            const QString e = key(QStringLiteral("Tab"), QString(), 0, true);
            if (!e.isEmpty()) err = e;
            const QString e2 = key(QStringLiteral("Tab"), QString(), 0, false);
            if (!e2.isEmpty()) err = e2;
            continue;
        }
        const QString e = key(QString(), QString(ch), 0, true);
        if (!e.isEmpty())
            err = e;
        const QString e2 = key(QString(), QString(ch), 0, false);
        if (!e2.isEmpty())
            err = e2;
    }
    return err;
}

} // namespace RemoteInput
