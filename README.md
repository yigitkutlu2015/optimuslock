# OptimusLock

BT (Bilgi Teknolojileri) sınıfları için çapraz platformlu bilgisayar yönetim ve izleme
uygulaması. **Windows** ve **Pardus (Linux)** üzerinde çalışır; sınıf bilgisayarları
Supabase üzerinden uzaktan yönetilir.

> Ayrıntılı kullanım rehberi (e-Okul aktarımı, nöbet, dijital pano, ortak ayarlar,
> APT deposu, sorun giderme): [WIKI.md](WIKI.md) · Web: https://optimuslock.netlify.app

## Özellikler

| Özellik | Açıklama |
|---|---|
| **Bilgisayar izleme** | Cihaz listesi, çevrimiçi durum, IP, son bağlantı zamanı, engel sayaçları |
| **Ekran kilidi** | Uzaktan kilit; klavye tabanlı kapatma önleme ile (Win, Alt+F4, Ctrl+Alt+Del vb. engellenir) |
| **Canlı ekran izleme** | Öğretmen, öğrenci ekranını uygulama içinde VNC tarzı canlı görüntüler (~4 fps, JPEG) |
| **Uzaktan kontrol** | İzleme penceresinde "Kontrolü Aç" ile fare ve klavye girdisi öğrenci bilgisayarına uzaktan gönderilir (Windows: SendInput, Pardus: XTest) |
| **Web engelleme** | Alan adları hosts dosyası üzerinden engellenir (Windows'ta yönetici yetkisiyle) |
| **Uygulama engelleme** | Belirlenen `.exe` dosyalarının çalıştırılması engellenir |
| **Görev yöneticisi engeli** | `DisableTaskMgr` kayıt defteri politikası (Windows) / süreç koruması (Linux) |
| **Dosya paylaşımı** | Supabase Storage üzerinden öğretmen→öğrenci dosya gönderimi |
| **Veyon tarzı cihaz görünümü** | Monitör (kart ızgarası) ve Liste (tablo) görünümü, anlık arama filtresi, durum rozetli kartlar |
| **Ayarlar bölümü** | Genel / Sunucu / Ekran İzleme / Hakkında / **Kaldır** sekmeleri; bağlantı testi, otomatik başlatma, yasal metinler, JSON anahtarı doğrulamalı kaldırma kilidi |
| **Yoklama & etkinlik** | Öğretmen mobil uygulamada tarih/derse göre yoklama (`var`/`yok`/`geç`/`izinli`) ve 0–5 etkinlik puanı |
| **Veli bildirimi** | Gün sonunda devamsızlık/etkinlik özetleri ayrı **Veli** uygulamasına iletilir |
| **Ders programı** | Haftalık ders programı yönetimi (öğretmen mobil + veli görünümü) |
| **Yönetim (ana program)** | Ayrı program `OptimusLockYonetim`: öğrenci listesi, veli kodu/PIN üretimi, e-Okul'dan toplu aktarım, nöbet yönetimi, pano duyuruları, ortak ayarlar |
| **e-Okul aktarımı** | Sınıf listesini kopyala-yapıştır (TSV/CSV); başlık eşleme, önizleme, aynı sınıf+numarada tekilleştirme, toplu ekleme, isteğe bağlı veli kodu üretimi |
| **Nöbet sistemi** | Sıralı öğretmen listesi (↑/↓), tarih bazlı nöbet görevleri, döngüsel otomatik dağıtım (`nobet.gunluk`, `nobet.yer`, `nobet.son_index`) |
| **Dijital Pano** | Ayrı program `OptimusLockPano`: tam ekran saat ve Türkçe uzun tarih, içinde bulunulan ve sıradaki ders, duyuru karuseli (10 sn), yoklama özeti, 30 sn'de bir yenileme |
| **Ortak ayarlar** | `ayarlar` tablosu (`kurum_kodu + anahtar`); Pano, Veli ve diğer programlar aynı ayarları okur |
| **Rol bazlı arayüz** | Öğretmen: izleme ekranı + masaüstü kısayolu · Öğrenci: yalnızca tepsi simgesi (penceresiz) |

## İlk Kurulum

1. **Supabase şemasını oluşturun**: Supabase panelinde *SQL Editor*'ü açıp
   [`supabase/schema.sql`](supabase/schema.sql) dosyasının tamamını çalıştırın.
   Bu; `devices`, `commands`, `blocklist`, `share_files`, `students`, `yoklama`,
   `etkinlik`, `ders_programi`, `veli_bildirim` tablolarını, RLS
   politikalarını ve `optimuslock-shares` depolama bucket'ını kurar.
   Yeni modüller (e-Okul aktarımı, nöbet, pano duyuruları, ortak ayarlar) için
   ardından [`supabase/schema-ek.sql`](supabase/schema-ek.sql) dosyasını da
   çalıştırın (`students.tc_no`, `students.ogrenci_no`, `nobet_ogretmen`,
   `nobet_gorev`, `pano_duyuru`, `ayarlar` tabloları — idempotent).
   (Eski `duyurular` tablosu bu şema ile otomatik düşürülür.)
   **Kayıt onay e-postaları** sizin e-posta adresinizden gönderilsin ise
   [`supabase/EMAIL-AYAR.md`](supabase/EMAIL-AYAR.md) kılavuzundaki SMTP
   ayarlarını yapın (Outlook/Hotmail uygulama şifresi + Supabase SMTP settings).
2. **Uygulamayı başlatın**. İlk açılışta kurulum sihirbazı otomatik olarak açılır:
   - Rolü seçin (Öğrenci / Öğretmen)
   - KVKK aydınlatma metni, gizlilik politikası ve kullanım koşullarını onaylayın
   - Supabase **Project URL** ve **anon public key** girin
     (Supabase paneli → Project Settings → API)
   - Bilgisayar adını yazın; cihaz kaydı Supabase'e otomatik yapılır
3. Kurulum sonrası:
   - **Öğrenci**: uygulama **penceresiz** başlar (yalnızca görev çubuğu simgesi);
     bilgisayar her açılışında otomatik başlatılır. Tepsi simgesine tıklayınca
     durum penceresi açılır.
   - **Öğretmen**: **OptimusLock** masaüstü kısayolu oluşturulur ve izleme
     ekranı açılır.

## Derleme

Gereksinimler: Qt 6.8+ (Core, Gui, Widgets, Network), CMake ≥ 3.21, bir C++17
derleyicisi (MinGW 13 / MSVC / GCC).

```bash
# Windows (MinGW) — örnek
cmake -S . -B build -G Ninja ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64 ^
  -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe
cmake --build build
windeployqt build/OptimusLock.exe   # Qt DLL'lerini yanına kopyalar
```

> **Not:** Kaynak/derleme yolu Türkçe karakter veya boşluk içeriyorsa bazı araçlar
> (moc, windres) sorun çıkarabilir. Bu durumda build dizinini ASCII bir yola
> örneğin `C:\olbuild\OptimusLock-build` konumlayın; kaynak dosyalarındaki
> Türkçe metinler etkilenmez.

### Linux (Pardus)

```bash
sudo apt install qt6-base-dev qt6-base-dev-tools cmake ninja-build libx11-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Linux kod yolları `OL_HAVE_X11` ve `OL_HAVE_DBUS` ile derlenir; X11 ekran kilidi,
`/proc` tabanlı süreç engelleme, login1 D-Bus güç engeli ve `pkexec` ile
`/etc/hosts` güncellemesi kullanılır. Uygulama açılışta
`~/.config/autostart/optimuslock.desktop` dosyasını oluşturarak kendini
otomatik başlatır.

### AppImage (Pardus için önerilen kurulum)

Tek dosyalık, sisteme yazılmayan kurulum için `linux/build_appimage.sh`
betiği AppImage üretir (derleme + Qt kütüphanelerinin paketlenmesi +
`appimagetool` ile paketleme, hepsi tek komutta):

```bash
# Pardus üzerinde (tek makine, tek komut):
sudo apt install build-essential cmake ninja-build qt6-base-dev \
     qt6-base-dev-tools libx11-dev libgl1-mesa-dev curl file
bash linux/build_appimage.sh

# Çıktı: dist/OptimusLock-1.0.0-x86_64.AppImage (~38,7 MB)
chmod +x dist/OptimusLock-*.AppImage
./dist/OptimusLock-*.AppImage
```

> **WSL2 ile Windows'tan derlemek de mümkün:** Ubuntu (WSL2) üzerine aynı
> paketler kurulur (`sudo apt install build-essential cmake ninja-build
> qt6-base-dev qt6-base-dev-tools libx11-dev libgl1-mesa-dev curl file
> desktop-file-utils pkg-config`), proje WSL dosya sistemine kopyalanır
> (örn. `~/OptimusLock`; `/mnt/c` üzerinden derlemek belirgin şekilde
> yavaştır) ve `bash linux/build_appimage.sh` aynı şekilde çalıştırılır.
> Üretilen AppImage, WSL'den Windows tarafına (örn. `cp dist/*.AppImage
> /mnt/c/...`) kopyalanabilir.

Betik şunları yapar:

1. Uygulamayı `Release` modunda derler.
2. `OptimusLock.AppDir` oluşturur: ikon + `.desktop` + `AppRun` sarmalayıcı.
3. Qt6 eklentilerini (`platforms`, `imageformats`, `tls`, …) kopyalar;
   gereksizlerini (`sqldrivers`, `qml`, …) ayıklar.
4. `ldd` ile tüm çalışma zamanı bağımlılıklarını toplar — glibc, yükleyici,
   GPU/X11 sürücüleri gibi sistem kitaplıkları dışarıda bırakılır.
5. `appimagetool` ile tek `.AppImage` dosyası üretir (FUSE gerekmez;
   yoksa otomatik olarak çıkarma modunda çalışır).

**Öğrenci bilgisayarına dağıtım:** `OptimusLock.AppImage` dosyasını sabit bir
dizine koyun (örn. `/opt/OptimusLock.AppImage` ya da ev dizini) ve
çalıştırılabilir yapın. Açılışta otomatik başlatma, uygulama
`$APPIMAGE` değişkeninden kendi gerçek yolunu yazdığı için AppImage'ın
taşınmadığı sürece çalışır. Tepsi simgesi + penceresiz arka plan, ilk açılış
sihirbazı ve görev yöneticisi engeli Windows'takıyla aynıdır.

> **Not:** Ekran yakalama (canlı izleme + X11 klavye kilidi) **X11 oturumunda**
> çalışır. Pardus'ta Wayland oturumu kullanılıorsa oturum seçim ekranından
> "X11" veya "Xorg" seçilmelidir; uygulama Wayland'de çalışmaya devam eder
> ancak ekran görüntüsü/klavye kilidi özellikleri kısıtlanır.

### .deb paketi (Debian/Pardus için — kendinden bağımlı)

AppImage'a alternatif olarak standart Debian paketi üretilebilir.
Paket **Qt kütüphanelerini içinde taşır**; hedef sistemde Qt6 kurulu
olmak zorunda değildir (paket adı/Qt sürüm farkından bağımsız):

```bash
# Pardus/Debian üzerinde (tek komut):
bash linux/build_deb.sh

# Çıktı: dist/optimuslock_1.0.0_amd64.deb (~29 MB)
sudo apt install ./dist/optimuslock_1.0.0_amd64.deb   # kurulum
sudo apt remove optimuslock                            # kaldırma
```

Betik:

1. Uygulamayı `Release` modunda derler (mevcut `build-linux/` varsa
   yapılandırmayı tekrarlamaz).
2. Qt eklentilerini (platform, tls, imageformats, xcbglintegrations ...)
   ve `ldd` ile bulunan tüm çalışma zamanı kütüphanelerini paketin içine
   kopyalar (üç tur tarama: dolaylı bağımlılıklar dahil).
3. Paketlenmeyen çekirdek kitaplıkları (`libc6`, `libgcc_s`, GL sürücüleri)
   için sistem bağımlılıklarını `ldd` + `dpkg -S` ile otomatik hesaplar;
   `Depends` genellikle `libc6 (>= X), libgcc1` ile sınırlı kalır.
4. Dosyaları dağıtır: `/usr/lib/OptimusLock/` (ikili + `lib/` + `plugins/`)
   + `/usr/bin/OptimusLock` açtırıcısı + masaüstü girişi + hicolor ikonu.
5. `dpkg-deb` ile `dist/optimuslock_<sürüm>_amd64.deb` üretir.

### Yardımcı programlar (Yönetim + Dijital Pano)

Aynı kök `CMakeLists.txt` iki ek hedef derler:

| Hedef | Exe | Paket | Açıklama |
|---|---|---|---|
| Yönetim | `OptimusLockYonetim` | `optimuslock-yonetim` | Ana program: öğrenci, e-Okul aktarımı, nöbet, pano duyuruları, ayarlar |
| Pano | `OptimusLockPano` | `optimuslock-pano` | Tam ekran dijital pano (saat, ders programı, duyurular, yoklama) |

```bash
# Windows: iki hedefi derle + windeployqt ile payload hazırla + NSIS kurulumları
cmake --build C:\olbuild\OptimusLock-build --target OptimusLockYonetim OptimusLockPano
windeployqt --release --dir C:\olbuild\opt-yonetim C:\olbuild\opt-yonetim\OptimusLockYonetim.exe
windeployqt --release --dir C:\olbuild\opt-pano    C:\olbuild\opt-pano\OptimusLockPano.exe
powershell -ExecutionPolicy Bypass -File installer\build_yardimci.ps1
#   → dist\OptimusLock Yönetim Setup 1.0.0.exe + dist\OptimusLock Pano Setup 1.0.0.exe

# Linux (WSL Debian 12): hedefleri derle + fat .deb paketleri
cmake --build build-linux --target OptimusLockYonetim OptimusLockPano
bash linux/build_deb_ek.sh hepsi     # dist/optimuslock-yonetim_*.deb + optimuslock-pano_*.deb
```

APT deposu standart `dists/` düzenindedir (`linux/make_repo.sh`):

```bash
echo 'deb [trusted=yes] https://optimuslock.netlify.app/apt pardus main' \
  | sudo tee /etc/apt/sources.list.d/optimuslock.list
sudo apt update
sudo apt install optimuslock optimuslock-yonetim optimuslock-pano
```

> **glibc notu:** Paket, derlendiği ortamın glibc'ini gerektirir. En
> taşınabilir paket **hedefe yakın/eski glibc'li bir ortamda** derlenir.
> **Aktif yol: Debian 12 (bookworm) WSL dağıtımı** — resmi bookworm
> rootfs `wsl --import` ile kurulur, üzerine `apt` ile Qt 6.4.2 ve derleme
> araçları yüklenir, `linux/build_deb.sh` / `linux/build_appimage.sh`
> orada çalıştırılır. Üretilen paket `Depends: libc6 (>= 2.36)` ile
> **Debian 12 / Pardus 23 ve üzeri** tüm sürümlerde çalışır:

```bash
# Debian 12 WSL içinde (özet):
# 1) Resmi bookworm rootfs indirilir (Docker Hub library/debian:bookworm,
#    SHA256 katman doğrulamasıyla) ve `wsl --import Debian12 <dizin>` ile kurulur.
# 2) apt ile derleme araçları + Qt6 kurulur:
wsl -d Debian12 -u root -- bash -c \
  "apt-get update && apt-get install -y build-essential cmake ninja-build \
   qt6-base-dev qt6-base-dev-tools libx11-dev libgl1-mesa-dev \
   curl file desktop-file-utils pkg-config"
# 3) Proje WSL dosya sistemine kopyalanır (örn. /root/optimuslock;
#    /mnt/c üzerinden derlemek belirgin şekilde yavaştır) ve:
wsl -d Debian12 -u root -- bash -c "cd /root/optimuslock && bash linux/build_deb.sh"
# 4) Çıktı Windows tarafına kopyalanır:
#    cp dist/optimuslock_1.0.0_amd64.deb /mnt/c/.../OptimusLock/dist/
```

> **Alternatif (eski, kanıtlanmış):** Pardus 19.5 (Debian 10 tabanlı,
> glibc 2.28) WSL içinde Qt 6.2.4 kaynağa derlenerek `/opt/Qt-6.2.4`
> altına kurulur; betikler `/opt/Qt-*` yollarını otomatik bulur. Çıkan
> paket `glibc 2.28` gerektirdiğinden daha eski Pardus sürümlerinde de
> çalışır — ancak Qt 6.2.4 OpenSSL 1.1 ile derlendiğinden aşağıdaki
> OpenSSL notu bu yol için geçerlidir.

> **AppImage:** `build_appimage.sh` `/opt/Qt-*` algılama desteğine sahiptir
> ve `build_deb.sh` ile aynı kaynak ağacından üretildiği için iki paket
> daima senkrondur. Aktif ortamda (Debian 12) üretilen AppImage
> `glibc 2.36` ile **Debian 12+/Pardus 23+** üzerinde çalışır (offscreen
> çalıştırma testi geçti).

> **OpenSSL notu:** Aktif paketler Qt 6.4.2 ile **OpenSSL 3** ile
> derlenmiştir; Debian 12+/Pardus 23+ zaten OpenSSL 3 içerdiğinden ek
> paketleme gerekmez. Yalnızca eski Pardus-native (Qt 6.2.4) paketlerinde
> TLS eklentisi OpenSSL 1.1 ister; o yolda `libssl.so.1.1` +
> `libcrypto.so.1.1` paketin içine kopyalanır (`OL_OPENSSL11_DIR=<dizin>`
> ile yol verilebilir) — Pardus 25'te kök neden simülasyonuyla
> doğrulandı.

### Diğer Linux dağıtımları

`build_appimage.sh` Debian/Pardus paket adlarını kullanır; farklı bir
dağıtımda Qt6 yolları farklıysa betikteki `QT_PLUGINS_SRC` arama listesine
kendi yolunuzu ekleyin. Dağıtıma özgü paketleme (RPM, DEB) gerekirse
`install(TARGETS ...)` hedefi zaten tanımlıdır.

## Kurulum Paketi (Windows)

Windows kurulumu **NSIS** ile üretilir ve electron-builder'ın (Görev
Panosu ile aynı) *assisted* Modern UI sihirbazını birebir taklit eder:
kurulum türü sayfası → hedef dizin → kurulum ilerlemesi → bitiş
(uygulamayı çalıştır seçeneğiyle). Tek bir `OptimusLock Setup 1.0.0.exe`
dosyası dağıtır; ayrı `app\` klasörü gerekmez.

```powershell
# 1) Uygulamayı derleyin ve windeployqt çalıştırın (yukarıdaki Derleme bölümü)
# 2) Kurulum paketini üretin (destek aşaması + 2 geçişli NSIS derlemesi):
powershell -ExecutionPolicy Bypass -File installer\build_nsis.ps1
# Çıktı: dist\OptimusLock Setup 1.0.0.exe
# Ayrıca Masaüstü\OptimusLock-Kurulum\ klasörüne kopyalanır.
```

Bileşenler (`installer\`):

| Dosya | Görev |
|---|---|
| `OptimusLock.nsi` | NSIS başlığı: tanımlar, ikonlar, diller, uzantı makroları |
| `build_nsis.ps1` | Sahneleme + makensis'i iki geçişte çalıştırır |
| `nsis-templates\` | electron-builder NSIS şablonları (kaynak: app-builder-lib; `LICENSE-electron-builder.txt` + `LICENSE-attribution.txt`) |
| `regen_nsis_messages.js` | Türkçe/İngilizce LangString dosyalarını yml kaynaklarından üretir |
| `nsis-plugins\x86-unicode\` | Şablonların istediği eklenti DLL'leri (UAC, StdUtils, WinShell, nsProcess, ...) |

Kurulum sihirbazı şunları yapar:

1. **Yükleme Ayarlarını Seçin**: *Bu bilgisayardaki herkes için*
   (`C:\Program Files`, UAC ile) veya *Sadece benim için*
   (`%LOCALAPPDATA%\Programs\OptimusLock`, yetki gerekmez).
2. **Hedef dizini seçimi**: varsayılan dizin, *Gözat* ile değiştirilebilir.
3. **Bileşenler**: kurulumun *Öğretmen / Öğrenci* sayfası.

   | Bileşen | Varsayılan | Ne yapar |
   |---|---|---|
   | Öğretmen Konsolu | ✓ seçili | Panel, canlı ekran izleme, cihaz yönetimi, dosya paylaşımı, görev kilidi. Masaüstü kısayolu oluşturulur. |
   | Öğrenci Modu | ✗ seçili değil | Masaüstü kısayolu oluşturulmaz, uygulama açılışta otomatik başlatılır (`HKCU`/`HKLM\...\Run`) ve tepsi simgesinde kalır. |
   | Temel Dosyalar | ✓ zorunlu | Program dosyaları; kaldırılamaz (`SectionIn RO`). |

   Seçim, sihirbazda yapılacak; sessiz (`/S`) kurulumda bileşenler varsayılan
   durumlarıyla kurulur. Kaldırma programı bileşenlerin eklediği kısayolları
   ve `Run` girdisini de siler.
4. Dosyaları hedefe kopyalar; varsa önceki kurulum sessiz kaldırılır
   (yükseltme yolu), çalışan uygulama kapatılır.
5. Masaüstü + Başlat menüsü kısayollarını oluşturur (seçilen bileşenlere göre).
6. Kayıt defteri: `Uninstall` girdisi (DisplayName, EstimatedSize,
   NoModify/NoRepair...) ve kurulum anahtarı (InstallLocation,
   KeepShortcuts, ShortcutName).
7. Öğrenci Modu seçildiyse uygulama kendisi `HKCU`/`HKLM\...\Run` yazarak
   açılışta başlatır; kaldırma programı bu girdiyi de temizler.

Toplu/sessiz kurulum (BT sınıfları için, komut isteminden):

```bat
:: kullanıcıya özel (varsayılan; yönetici yetkisi gerekmez)
"OptimusLock Setup 1.0.0.exe" /S

:: tüm kullanıcılar için (yönetici olarak çalıştırın)
"OptimusLock Setup 1.0.0.exe" /S /allusers
```

Kaldırmak için **yalnızca uygulama içindeki** *Ayarlar → Kaldır* sekmesi
kullanılır (bkz. aşağıdaki *Kaldırma kilidi*). Denetim Masası ya da doğrudan
çalıştırılan kaldırma programı **reddedilir**.

### Kaldırma kilidi (JSON anahtarı doğrulamalı)

Kurulumdan sonra `Uninstall OptimusLock.exe` dosyasını sessiz/sessiz olmayan
herhangi bir yoldan çalıştırmak **imkânsızdır**: kaldırma programı iki koşulu
**aynı anda** doğrular, aksi hâlde Türkçe uyarı gösterir ve `SetErrorLevel 1`
ile çıkar (hiçbir dosya silinmez):

1. Komut satırında `--ol-permit=<64 haneli onaltılık jeton>` seçeneği bulunmalı.
2. Kurulum dizinindeki `.ol-uninstall` dosyasının içeriği bu jetonla **birebir**
   eşleşmeli; dosya okunduktan hemen sonra **silinir** (tek kullanımlık).

`.ol-uninstall` dosyası uygulama tarafından yazılır; yani kaldırma yalnızca
**uygulama içinden** başlatılabilir:

1. *Ayarlar → Kaldır* sekmesine gidin.
2. **Kurulum JSON dosyasını seçin** (`optimuslock-kurulum.json`). Uygulama
   dosyadaki `supabaseUrl`, `supabaseAnonKey`, `kurumKodu`, `kurumAdi`
   alanlarını kayıtlı kurulum değerleriyle **karşılaştırır**; eşleşmiyorsa
   kaldırma başlamaz.
3. Onay penceresinde *Kaldır* düğmesine basın: uygulama 64 haneli rastgele
   jeton üretir, `.ol-uninstall` dosyasına yazar, kaldırma programını
   `--ol-permit=<jeton>` argümanıyla arka planda başlatır ve kendini kapatır.

> Bu yüzden **yanlış anahtarla, elle ya da üçüncü bir araçla kaldırma yapılamaz.**
> Kaldırma kilidi NSIS `customUnInit` makrosunda uygulanır
> (`installer\OptimusLock.nsi`).

## Mobil Uygulama (Android / iOS)

`mobile/` klasörü **Flutter** ile yazılmış telefondur (Android + iOS ortak
kaynak). Öğretmen ya da yöneticinin telefonunda çalışır:

- **E-posta/şifre girişi** — web sitesinde oluşturulan hesapla Supabase Auth
  girişi; oturum saklanır, jeton süresi dolunca otomatik yenilenir, sağ üstteki
  çıkış ikonuyla kapatılır. Girişte **Enter** ile gönderim yapılır.
- **QR ile cihaz ekleme** — web panelindeki *Kontrol Paneli* bölümündeki QR
  kodu taranır, telefona cihaz adı yazılır, bilgisayar Supabase'e kaydedilir.
- **Cihazlar** — kurumun bilgisayarları çevrimiçi durumuyla listelenir;
  tek dokunuşla ekran kilidi açılır/kapatılır (`commands` → `lock`/`unlock`).
- **Yoklama** — öğretmen seçtiği tarih/derse göre öğrenci listesini alır;
  her öğrenci için durum (`var` / `yok` / `geç` / `izinli`) ve not girilir.
  **Etkinlik** sekmesinden aynı listede 0–5 arası katılım puanı verilir.
  *Gün Sonu Veli Bildirimi* düğmesi, o günün devamsızlıklarını
  `veli_bildirim` tablosuna yazar (aynı öğrenci/tarih için tekrar göndermez).
- **Öğrenciler** — öğrenci adı, sınıf ve veli bilgileri (veli adı, telefon,
  e-posta) yönetilir; her öğrenciye 8 haneli **veli kodu** (ve isteğe bağlı
  PIN) üretilir. Veli kodu aileye verilir.
- **Ders Programı** — haftalık dersler (gün, başlangıç/bitiş, ders adı,
  öğretmen, sınıf) eklenir, düzenlenir, silinir; yoklama ekranındaki ders
  seçimi bu programdan beslenir.

### Veli Uygulaması (`veli/`)

Ayrı bir Flutter uygulamasıdır (**OptimusLock Veli**, paket
`com.optimuslock.veli`); öğretmen uygulamasının modu değildir. Aile, öğretmenden
aldığı **veli kodu** (varsa PIN ile) ile giriş yapar:

- **Bildirimler** — öğretmenin gün sonunda gönderdiği devamsızlık/etkinlik
  bildirimleri; dokununca okundu işaretlenir (sekmede okunmamış rozeti).
- **Yoklama** — son 30 günün yoklama kayıtları ve günlük etkinlik puanları
  (durum rozetleri: Var/Yok/Geç/İzinli), dönem özeti.
- **Ders Programı** — çocuğun sınıfının haftalık ders programı.

```powershell
# Android APK (bu bilgisayarda derlenir)
cd veli
flutter pub get
flutter analyze
flutter build apk --release
# Çıktı: veli\build\app\outputs\flutter-apk\app-release.apk
```

**Klavye kontrolleri** (telefona/tablete harici klavye takılıysa):

| Tuş | Cihazlar | Yoklama |
|---|---|---|
| ↑ ↓ (← →) | seçim | seçim |
| Enter / Boşluk | kilitle / kilidi aç | durumu ilerlet |
| Delete | cihaz kaydını sil (onaylı) | — |

```powershell
# Android APK (bu bilgisayarda derlenir)
cd mobile
flutter pub get
flutter analyze
flutter build apk --release
# Çıktı: mobile\build\app\outputs\flutter-apk\app-release.apk
```

> **iOS**: derleme macOS + Xcode gerektirir (Apple lisans kısıtlaması).
> Adımlar için `mobile/IOS_BILGI.md` dosyasına bakın.

Paket kimliği `com.optimuslock.optimuslock`, uygulama adı **OptimusLock Mobil**
'dir; kamera izni QR taraması için manifestte tanımlıdır.

## Canlı Ekran İzleme (VNC tarzı)

Öğretmen ekranında bir bilgisayara **çift tıklayın** veya araç çubuğundaki
**Canlı İzle** düğmesine basın: seçili bilgisayarın ekranı yeni bir pencerede
canlı olarak görüntülenir.

- **Öğrenci tarafı** (`src/stream/ScreenStreamer.*`): 5901 numaralı portta
  dinler, izleyici bağlanınca ekranı yakalar (~4 fps, en fazla 1280 px genişlik,
  JPEG kalitesi 60) ve big-endian uzunluk önekli JPEG kareler olarak gönderir.
- **Öğretmen tarafı** (`src/stream/ScreenReceiver.*` + `src/ui/ScreenViewerDialog.*`):
  Bağlanır, el sıkışmada **cihaz kimliğini** doğrular (yetkisiz istemciler
  reddedilir), kareleri alıp pencerede gösterir. Duraklat, otomatik yeniden
  bağlanma ve fps/çözünürlük bilgisi içerir.
- **Protokol**: `OLSCREEN 1 <deviceId>\n` → `OK\n` → ardışık
  `[4 byte BE uzunluk][JPEG veri]` kareleri. Standart VNC (RFB) istemcileriyle
  uyumlu değildir; uygulama içi izleme içindir.

### Uzaktan kontrol (İzleme ve Kontrol)

Araç çubuğundaki **İzleme ve Kontrol** düğmesi (veya pencere) aynı görüntü
akışını açar; **Kontrolü Aç** düğmesine bastıktan sonra öğretmen fare ve
klavyesini doğrudan öğrenci bilgisayarında kullanabilir:

- **Öğrenci tarafı** (`src/platform/RemoteInput.*`): Girdi olaylarını
  işletim sistemine uygular — Windows'ta `SendInput`, Pardus'ta çalışma
  anında yüklenen **XTest** (`libXtst`, dlopen; derleme bağımlılığı yok).
- **Taşıma**: Aynı 5901 bağlantısı üzerinde `INP {json}\n` satırları
  (`op`: `move` / `button` / `key` / `text`). Görüntü yalnızca öğretmenin
  izleyici olarak kimlik doğrulamasından sonra girdi kabul eder.
- **Etkileşim**: Görüntüye fareyle tıklama/tekerlek, klavye tuşları,
  penceredeki hızlı tuşlar (Esc, Tab, Enter …) ve Unicode metin gönderme.
  Ayrıca öğrenci ekranını **kilitleme / kilidi açma** komutları gönderilebilir.
- Kapatma veya bağlantı kopmasında girdi otomatik olarak durur; kontrol
  her zaman öğretmenin açıkça açtığı bir moddur.

### Güvenlik duvarı

İlk çalıştırmada Windows Defender, `OptimusLock.exe` için **gelen** bağlantı
izi (TCP 5901) isteyecektir — sınıf makinelerinde "Özel ağ" için izin verin.
Pardus'ta:

```bash
sudo ufw allow from 192.168.0.0/24 to any port 5901 proto tcp
```

> Not: Wayland oturumlarında ekran yakalama işletim sistemi tarafından
> kısıtlanabilir; Pardus'ta X11 oturumu önerilir.

## Mimari

```
src/
├── main.cpp                 # DPI, log, tema, kurulum akışı
├── app/AppConfig.*          # Kalıcı yapılandırma (JSON)
├── supabase/
│   ├── Models.h             # Device, Command, BlockEntry, ShareFile
│   └── SupabaseClient.*     # REST + Storage istemcisi (QNetworkAccessManager)
├── platform/
│   ├── Platform.*           # OS'e özgü: klavye kancası, hosts, kayıt defteri, X11
│   └── RemoteInput.*        # Uzaktan fare/klavye girdisi (SendInput / XTest)
├── stream/
│   ├── ScreenStreamer.*     # Öğrenci: JPEG kare yayın sunucusu (port 5901) + INP
│   └── ScreenReceiver.*     # Öğretmen: yayın istemcisi + girdi gönderimi
├── core/
│   ├── Agent.*              # Hizmet sahibi ve sinyal yönlendirici
│   ├── HeartbeatService.*   # Cihaz kaydı + periyodik son görülme
│   ├── CommandService.*     # pending komutları dinler ve uygular
│   ├── WebBlocker.*         # hosts dosyası yönetimi
│   ├── AppBlocker.*         # exe engelleme
│   ├── TaskGuard.*          # Görev yöneticisi / çıkış koruması
│   ├── FileShareService.*   # Storage indirme/yükleme
│   └── LockController.*     # Ekran kilidi + klavye engelleme
└── ui/                      # Sihirbaz, izleme ekranı, öğrenci penceresi, kilit ekranı
    ├── MainWindow.*         # Öğretmen ekranı (Veyon tarzı monitör/liste görünümü)
    ├── DeviceCard.*         # Monitör görünümünde cihaz kartı
    ├── SettingsDialog.*     # Ayarlar (Genel/Sunucu/Ekran İzleme/Hakkında/Kaldır)
    └── ...                  # SetupWizard, ScreenViewerDialog, ControlDialog, BlockListDialog, LockScreen
```

## Supabase Şeması (özet)

- **kurumlar** — web sitesinden "Kayıt Ol" ile açılan öğretmen hesapları:
  `id` (auth.users), `kod` (öğretmenin seçtiği kurum kodu, eşsiz), `ad`
- **devices** — her bilgisayar bir satır: ad, rol, OS, IP, `last_seen`, durum
  bayrakları, `kurum_kodu`
- **commands** — öğretmen→öğrenci komutları (`lock`, `unlock`, `taskguard`,
  `reload`, `send_file`, `message`); `device_id` NULL ise tüm sınıfayayın;
  `kurum_kodu` broadcast komutun ait olduğu okulu taşır
- **blocklist** — `web` | `app` türünde engel kayıtları (`kurum_kodu` ile
  eşsiz: aynı alan adı farklı okullarda engellenebilir)
- **share_files** — gönderilen dosya kayıtları (dosyanın kendisi
  `optimuslock-shares` bucket'ında)
- **students** — sınıf listesi: öğrenci adı, sınıf, veli bilgileri
  (`veli_adi`, `veli_tel`, `veli_email`), `veli_kod` (eşsiz, Veli uygulaması
  giriş anahtarı) ve isteğe bağlı `veli_pin_hash` (sha256 hex)
- **yoklama** — günlük yoklama: `student_id`, `tarih`, `ders_id` (nullable),
  `durum` (`var`/`yok`/`gec`/`izinli`), `alan`, `notlar`; öğrenci+tarih+ders
  için eşsiz indeks (çift kayıt engellenir)
- **etkinlik** — katılım puanı: `puan` (0–5), `baslik`, `notlar`, `tarih`,
  `ders_id`
- **ders_programi** — haftalık program: `gun` (1=Pazartesi…7=Pazar),
  `baslangic`, `bitis`, `ders_adi`, `ogretmen`, `sinif`
- **veli_bildirim** — gün sonunda ailelere giden bildirim: `tip`
  (`yoklama`/`etkinlik`/`genel`), `baslik`, `icerik`, `okundu`

**Çok kiracılık:** Tüm tablolarda `kurum_kodu` sütunu vardır; uygulama
sorgularına kurum filtresi eklenir (`Agent`, `WebBlocker`, `AppBlocker`,
`CommandService`, `FileShareService`, `HeartbeatService`). Böylece her okul
yalnızca kendi cihazlarını, komutlarını ve listelerini görür. Mevcut veritabanı
için `supabase/schema.sql` sonundaki geçiş (migration) bloğunu çalıştırın.

**Web sitesi kayıt akışı:** `web/index.html` içinde gömülü Supabase bilgileriyle
`/auth/v1/signup` kullanılır; hesap `kurumlar` satırıyla eşleşir. Öğretmen
giriş yaptığında paneli **optimuslock-kurulum.json** dosyasını üretir
(`supabaseUrl`, `supabaseAnonKey`, `kurumKodu`, `kurumAdi`) — öğrenci
bilgisayarındaki kurulum sihirbazına sürüklenince alanlar otomatik dolar
(`SupabasePage::applyConfigFile`). E-posta doğrulaması açıksa kurum satırı
girişten sonra "tamamlama modu"yla yazılır.

> **Güvenlik notu:** Uygulama anon anahtarla çalıştığı için tablo politikaları
> bilinçli olarak geniş (`anon` role için `for all ... using (true)`). Bu, sınıf
> içi laboratuvar kullanımı için kolaylık sağlar ancak herkes bu tablolara
> erişebilir. Geniş ağlara açmadan önce Supabase Auth + rol bazlı RLS
> politikalarına geçilmesi önerilir. `kurumlar` tablosu ise yalnızca
> giriş yapmış kullanıcının kendi satırını okuyup yazabilir (`auth.uid() = id`).

## Test

VNC akışı bağımsız olarak test edilebilir:

```bash
cmake -S tests -B build-tests -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64
cmake --build build-tests
./build-tests/vnc_test.exe             # yetkili kimlik: kare akışı doğrulanır
./build-tests/vnc_test.exe --wrong-id  # yetkisiz kimlik: bağlantı reddedilmeli
```

Her iki komut da `exit 0` ile çıkmalıdır; ilk test `vnc_test_frame.jpg`
dosyasına gerçek bir ekran karesi kaydeder.

## Loglar

Windows: `%LOCALAPPDATA%\OptimusLock\OptimusLock\optimuslock.log`
Linux: `~/.local/share/OptimusLock/OptimusLock/optimuslock.log`

5 MB üzerinde döner, eski sürüm `.old` olarak saklanır.

## Yasal Metinler

KVKK aydınlatma metni, gizlilik politikası ve kullanım koşulları
`resources/texts/` altında yer alır ve kurulum sihirbazında görüntülenir.
Metinler **şablondur**; kullanımdan önce kurumunuzun hukuk birimi tarafından
onaylanmalıdır.

## Lisans

Kurum içi kullanım için geliştirilmiştir.
