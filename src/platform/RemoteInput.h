#pragma once

#include <QString>

// Uzaktan girdi enjeksiyonu: öğretmenin "İzleme ve Kontrol" ekranından
// gönderdiği fare/klavye olaylarının öğrenci bilgisayarında uygulanması.
//
// Windows : SendInput (USER32)
// Linux   : XTest (libXtst) — çalışma anında dlopen edilir, derleme bağımlılığı yok
// Diğer   : desteklenmez (available() false döner)
//
// TÜM çağrılar GUI ana iş parçacığından yapılmalıdır (ScreenStreamer'ın
// socket sinyalleri zaten ana iş parçacığındadır).
namespace RemoteInput {

// Enjeksiyon yapılabiliyor mu?
bool available();

// Kullanılan arka ad ("SendInput" / "XTest" / "Yok")
QString backend();

// Fare imleci taşı (nx, ny: 0.0–1.0 ekran oranı)
QString move(double nx, double ny);

// Fare tuşu: button 1=sol, 2=sağ, 3=orta, 4=tekerlek yukarı, 5=tekerlek aşağı
// down=true → bas, false → bırak. Tekerlek için down yoksayılır.
QString button(double nx, double ny, int button, bool down);

// Klavye tuşu. name: Qt tuş adı ("Return", "Escape", "Up", "F5", "a" ...)
// text: yazdırılabilir karakter ise metin (Qt olayının text'i); boş değilse
//       Unicode olarak gönderilir ve name yok sayılır.
// mods: Qt modifier bayrakları (ShiftModifier=0x02000000, ControlModifier=0x04000000,
//       AltModifier=0x08000000, MetaModifier=0x10000000)
QString key(const QString& name, const QString& text, quint32 mods, bool down);

// Serbest metin gönderimi (klavye kutusundan) — Unicode karakter karakter.
QString text(const QString& value);

} // namespace RemoteInput
