# Pardus Mağaza (Pardus Yazılım Merkezi) — Kabul Kılavuzu

Bu belge, OptimusLock'un **Pardus'un kendi uygulama mağazasında** listelenmesi
için gerekenleri ve bu depoda yapılan hazırlıkları anlatır.

## 1. Mağaza nasıl çalışır?

| Katman | Adres | Ne yapar |
|---|---|---|
| Web mağazası | https://apps.pardus.org.tr/ | Uygulama kataloğu, puan/indirme yorumları |
| İstemci | **Pardus Yazılım Merkezi** (`pardus-software`) | python3-apt ile **sistemdeki APT kaynaklarını** tarar, kurulumu `apt` ile yapar |
| Başvuru formu | https://apps.pardus.org.tr/suggestapp | Uygulama önerme: *Application Name, Website, Your Name, Your E-Mail Address, Why* |

Önemli: Yazılım Merkezi bir "yüklenme penceresi" değildir; **kaynak (repo)
eklenmemiş** bir .deb dosyasını mağazada göstermez. Yani iki şey gerekir:

1. Paketin bir **APT deposunda** yayında olması (aşağıdaki `make_repo.sh`),
2. Ekibin kataloğa alması için **öneri formunun** doldurulması.

Katalogdaki kategoriler: Development · **Education** · Enterprise · Games ·
Graphics · Internet · Multimedia · Office · Pardus Apps · System · Utilities.

## 2. Paketin mağaza şartlarına uyumu (bu depoda hazır)

### 2.1 Zorunlu dosyalar

| Dosya | Nerede | Durum |
|---|---|---|
| `.desktop` girdisi | `linux/OptimusLock.desktop` → `/usr/share/applications/` | ✓ `Categories=Education;System;Utility;`, `Keywords[tr]`, `GenericName[tr]`, `Comment[tr]` |
| İkon (hicolor) | `resources/optimuslock.png` → `/usr/share/icons/hicolor/256x256/apps/` | ✓ |
| **AppStream metainfo** | `linux/optimuslock.metainfo.xml` → `/usr/share/metainfo/` | ✓ ad, özet, açıklama, kategori, ana sayfa, başlatılabilir girdi, OARS içerik derecelendirmesi |
| `DEBIAN/control` | `linux/build_deb.sh` içinde üretilir | ✓ `Homepage`, `Section: education`, uzun Türkçe `Description` |
| `copyright` | `/usr/share/doc/optimuslock/copyright` (Debian biçimli) | ✓ |

> AppStream metainfo dosyası, GNOME Software / Discover / Pardus Yazılım
> Merkezi'nin uygulama adını, özetini ve kategorisini oradan almasını sağlar.
> Dosya yoksa mağaza girdisi "çıplak" kalır ve başvuru reddedilebilir.

### 2.2 Teknik şartlar

- **Bağımlılık**: paket "fat" (kendinden bağımlı) — hedefte Qt6 aranmaz.
  Yalnızca glibc ve sürücü kitaplıkları sistemden gelir.
- **Mimari**: `amd64`.
- **Sürüm desteği**: her iki ana sürüm de desteklenir — ayrıntılar
  [3. Pardus 25](#3-pardus-25-debian-13--trixie-tabanlı) ve
  [4. Pardus 23](#4-pardus-23-debian-12--bookworm-tabanlı) bölümlerinde.
- **Çalışma testi**: paket kurulduktan sonra `OptimusLock` komutu
  açılmalı ve sihirbaz çıkmalı (her iki sürümde de doğrulanmalı).
- **Kaldırma**: `sudo apt remove optimuslock` sorunsuz olmalı
  (paket `postinst`/`prerm` içinde kilitleme yapmaz — kilitleme yalnızca
  Windows NSIS kurulumunda vardır).

## 3. Pardus 25 (Debian 13 / trixie tabanlı)

| | |
|---|---|
| **Taban** | Pardus 25 = Debian 13.5 (trixie) — son ara sürüm: **25.2** (11 Eylül 2026) |
| **glibc** | 2.41 |
| **Paket** | `optimuslock_1.0.0_amd64.deb` (Debian 12'de derlendi — glibc 2.36 ≤ 2.41 olduğu için geriye dönük uyumlu) |
| **İsteğe bağlı** | `dist/optimuslock_1.0.0_trixie_amd64.deb` yerel trixie derlemesi (yayın dışı, yalnızca gerekirse) |

**Kurulum:**

```bash
# Doğrudan paketle
sudo apt install ./optimuslock_1.0.0_amd64.deb

# veya APT deposu yayındaysa
echo 'deb [trusted=yes] https://optimuslock.netlify.app/apt pardus main' | sudo tee /etc/apt/sources.list.d/optimuslock.list
sudo apt update
sudo apt install optimuslock optimuslock-yonetim optimuslock-pano
```

**Pardus 25 kontrol listesi:**

- [ ] `OptimusLock` menüden açılıyor, ikon görünüyor
- [ ] İlk açılışta kurulum sihirbazı çıkıyor
- [ ] Canlı izleme ve **uzaktan kontrol** (fare/klavye) X11 oturumunda çalışıyor
- [ ] `/usr/share/metainfo/optimuslock.metainfo.xml` kurulu, `appstreamcli validate` hatasız
- [ ] `sudo apt remove optimuslock` temiz kaldırıyor

> **Not:** Pardus 25 varsayılan olarak Wayland kullanabilir — ekran izleme ve
> uzaktan kontrol için oturum seçiminden **X11** seçilmelidir.

## 4. Pardus 23 (Debian 12 / bookworm tabanlı)

| | |
|---|---|
| **Taban** | Pardus 23 = Debian 12 (bookworm) — **23.5** ara sürümü Debian 12.15 güncellemelerini içerir |
| **glibc** | 2.36 |
| **Çekirdek** | Linux 6.1.0-53 (Pardus 23.5) |
| **Masaüstü sürümleri** | **XFCE** · **GNOME** · SERVER (ISO'lar: `Pardus-23.5-XFCE-amd64.iso`, `Pardus-23.5-GNOME-amd64.iso`) |
| **Paket** | `optimuslock_1.0.0_amd64.deb` — paket **bu ortamda** derlendi, birebir uyumlu |
| **Alternatif** | `OptimusLock-1.0.0-x86_64.AppImage` — kurulumsuz, tek dosya |
| **Sürüm ailesi** | 23.0 → 23.5 (son ara sürüm: **23.5**, 7 Ekim 2026) — hepsi Debian 12 tabanlıdır |

**Neden birebir uyumlu?** OptimusLock `.deb` paketi WSL **Debian 12**
(kitaplık sürümüyle aynı: glibc 2.36) üzerinde derlenir; Pardus 23'ün tüm
ara sürümleri (23.0–23.5) Debian 12 tabanlı olduğundan paket hiçbir uyarlama
gerektirmez. Qt6 paketin içindedir — hedefte Qt6, KF6 veya ek kütüphane
kurulması gerekmez.

**Kurulum:**

```bash
# .deb (önerilen)
sudo apt install ./optimuslock_1.0.0_amd64.deb

# veya AppImage (kurulum yok)
chmod +x OptimusLock-1.0.0-x86_64.AppImage
./OptimusLock-1.0.0-x86_64.AppImage

# veya OptimusLock APT deposu yayındaysa
echo 'deb [trusted=yes] https://optimuslock.netlify.app/apt pardus main' | sudo tee /etc/apt/sources.list.d/optimuslock.list
sudo apt update
sudo apt install optimuslock optimuslock-yonetim optimuslock-pano
```

**Sistem APT kaynakları** (Pardus 23.5 sürüm notlarından; kurulumda değişiklik
gerekmez — OptimusLock deposu bunlara **ek** olarak eklenir):

```
deb http://depo.pardus.org.tr/pardus yirbiuc main contrib non-free non-free-firmware
deb http://depo.pardus.org.tr/pardus yirbiuc-deb main contrib non-free non-free-firmware
deb http://depo.pardus.org.tr/guvenlik yirbiuc-deb main contrib non-free non-free-firmware
```

**Güncelleme:** Mevcut Pardus 23 sistemleri **Pardus Updater** uygulamasıyla
23.5'e güncellenir; OptimusLock paketi bu güncellemeden etkilenmez
(`apt upgrade` sırasında kendiliğinden yenilenir).

**Sınıf ortamı notları:**

- **Güvenlik duvarı**: canlı izleme/uzaktan kontrol için TCP **5901**
 öğretmen makinesinden öğrencilere açık olmalıdır:
  ```bash
  sudo ufw allow from 192.168.0.0/24 to any port 5901 proto tcp
  ```
- **Oturum**: ekran yakalama ve uzaktan kontrol **X11** oturumunda çalışır;
  Pardus 23 XFCE varsayılan olarak X11 kullanır, GNOME'de oturum seçiminden
  "Pardus (Xorg)" seçilebilir.
- **Depolama**: dosya paylaşımı Supabase Storage üzerinden çalışır; ek
  sunucu/kurulum gerekmez.

**Pardus 23 kontrol listesi:**

- [ ] `OptimusLock` menüden açılıyor, ikon görünüyor (AppStream kaydı: `appstreamcli validate` hatasız)
- [ ] İlk açılışta kurulum sihirbazı çıkıyor
- [ ] Öğretmen/öğrenci modu seçimi çalışıyor; öğrenci modunda yalnızca tepsi simgesi
- [ ] Canlı izleme ve **uzaktan kontrol** (fare/klavye) X11 oturumunda çalışıyor
- [ ] TCP 5901 güvenlik duvarı kuralı sınıf ağında çalışıyor
- [ ] `sudo apt remove optimuslock` temiz kaldırıyor (AppImage: dosyayı silmek yeterli)

> **Kaynak:** Pardus 23.5 sürüm notları —
> <https://pardus.org.tr/pardus-23-5-surum-notlari> ·
> İndirme: <https://pardus.org.tr/surumler/>

## 5. Yayına hazırlık

```bash
# 1) Paketleri derle (WSL Debian 12 / Pardus 25)
linux/build_deb.sh             # optimuslock (sınıf yönetimi)
linux/build_deb_ek.sh hepsi    # optimuslock-yonetim + optimuslock-pano

# 2) APT deposu üret (standart dists/ düzeni)
linux/make_repo.sh            # dist/  →  dist/apt
#    imzalı isterseniz:
#    OL_GPG_KEY=<keyid> linux/make_repo.sh

# 3) Doğrulama
find dist/apt -type f
```

Depo yapısı (25.12.2026'dan itibaren **`dists/` düzeni** — düz "flat" düzen
Netlify CDN'inde `/apt/./` yolu 404 döndürdüğü için terk edildi):

```
dist/apt/
  pool/optimuslock_1.0.0_amd64.deb
  pool/optimuslock-yonetim_1.0.0_amd64.deb
  pool/optimuslock-pano_1.0.0_amd64.deb
  dists/pardus/Release
  dists/pardus/main/binary-amd64/Packages
  dists/pardus/main/binary-amd64/Packages.gz
```

Yayınlama: `dist/apt/` klasörünün **tamamını** (`pool/` + `dists/`) sitenin
**`/apt/`** alt klasörüne kopyalayın (Netlify yayın klasöründe `apt/`).
Kullanıcıya şu komut verilir:

```bash
echo 'deb [trusted=yes] https://optimuslock.netlify.app/apt pardus main' | sudo tee /etc/apt/sources.list.d/optimuslock.list
sudo apt update
sudo apt install optimuslock optimuslock-yonetim optimuslock-pano
```

İmzalı depo kullanılıyorsa `[trusted=yes]` yerine `signed-by=` ile anahtar
verilir.

### 5.1 Yardımcı program paketleri (Yönetim + Dijital Pano)

| Paket | Açıklama | Boyut | SHA256 |
|---|---|---|---|
| `optimuslock` | Sınıf yönetimi (öğretmen + öğrenci) | ~29 MB | `cef54320…c5b9` |
| `optimuslock-yonetim` | Ana program: öğrenci/e-Okul aktarımı, nöbet, pano duyuruları, ortak ayarlar | ~30 MB | `4cc87321…ff02` |
| `optimuslock-pano` | Tam ekran dijital pano: saat, ders programı, duyurular, yoklama | ~29 MB | `b779e997…1752` |

- Her paket kendi Qt kütüphanelerini ve eklentilerini içerir (fat); hedefte Qt6
  gerekmez. Desktop dosyaları ve AppStream metainfo dosyaları ayrı ayrıdır
  (`OptimusLockYonetim.desktop`, `OptimusLockPano.desktop`).
- Windows tarafında aynı programların ayrı NSIS kurulum dosyaları vardır:
  `OptimusLock Yönetim Setup 1.0.0.exe` (`1bbf7a07…dfa27`) ve
  `OptimusLock Pano Setup 1.0.0.exe` (`3565f14e…53a481`);
  `installer/build_yardimci.ps1` ile derlenir.

## 6. Mağazaya başvuru

https://apps.pardus.org.tr/suggestapp adresindeki formu doldurun:

- **Application Name**: `OptimusLock`
- **Website**: `https://optimuslock.netlify.app/`
- **Your Name**: `cykdigital`
- **Your E-Mail Address**: `cykdigital@outlook.com.tr` (onay/ret yanıtları
  bu adrese gelir)
- **Why**: Öneri metni (aşağıdaki taslak)

> **Taslak "Why" metni:**
> OptimusLock, Türkiye'deki BT sınıfları için geliştirilmiş çapraz platformlu
> (Windows + Pardus) bilgisayar izleme ve yönetim aracıdır: cihaz listesi,
> çevrimiçi durum, uzaktan ekran kilidi, web/uygulama engelleme, dosya
> paylaşımı, canlı ekran izleme ve uzaktan fare/klavye kontrolü. **Pardus 25**
> (Debian 13 tabanlı) ve **Pardus 23** (Debian 12 tabanlı) için ayrı indirme
> kartları ve kurulum bölümleri vardır; her ikisi de Qt6 gerektirmeyen,
> kendinden bağımlı .deb paketiyle kurulur. Arayüzü tamamen Türkçedir ve
> eğitim kurumlarının KVKK yükümlülüklerine uygun aydınlatma metinleri
> içerir. Eğitim kategorisinde yer alması uygundur.
> Paket deposu: <depo adresi> · Kaynak: https://github.com/yigitkutlu2015/optimuslock

Ayrıca talep.pardus.org.tr üzerinden de talep açılabilir (mevcut kanal:
"Bilgi Bankası / Hata & Talep Bildirimi").

### Proje bağlantıları

| | |
|---|---|
| **Kaynak kod (GitHub)** | https://github.com/yigitkutlu2015/optimuslock |
| **Web sitesi** | https://optimuslock.netlify.app/ |
| **Paket bakım / iletişim** | `cykdigital` · `cykdigital@outlook.com.tr` |
| **deb Maintainer alanı** | `cykdigital <cykdigital@outlook.com.tr>` |

## 7. Kabul kontrol listesi

### Genel

- [ ] `optimuslock_<sürüm>_amd64.deb` `dpkg -i` ile kuruluyor
- [ ] `optimuslock-yonetim_1.0.0_amd64.deb` ve `optimuslock-pano_1.0.0_amd64.deb` kuruluyor; `OptimusLockYonetim` / `OptimusLockPano` menüden açılıyor
- [ ] `/usr/share/metainfo/optimuslock.metainfo.xml` paketin içinde
- [ ] `/usr/share/metainfo/optimuslock-yonetim.metainfo.xml` ve `optimuslock-pano.metainfo.xml` paketlerin içinde
- [ ] `appstreamcli validate linux/optimuslock.metainfo.xml` hatasız
- [ ] `desktop-file-validate linux/OptimusLock.desktop` hatasız
- [ ] APT deposu yayında ve `apt update` hatasız çekiyor
- [ ] apps.pardus.org.tr/suggestapp formu gönderildi (iletişim e-postası: `cykdigital@outlook.com.tr`)
- [ ] GitHub reposu yayında: https://github.com/yigitkutlu2015/optimuslock
- [ ] `dpkg -I optimuslock_*.deb` çıktısında `Maintainer: cykdigital <cykdigital@outlook.com.tr>` görünüyor

### Pardus 25 (trixie)

- [ ] Paket kuruluyor, sihirbaz açılıyor
- [ ] Menü girdisi ve ikon görünüyor
- [ ] X11 oturumunda canlı izleme + uzaktan kontrol çalışıyor
- [ ] `sudo apt remove optimuslock` temiz kaldırıyor

### Pardus 23 (bookworm)

- [ ] Paket kuruluyor, sihirbaz açılıyor
- [ ] AppImage seçeneği `chmod +x` ile çalışıyor
- [ ] X11 oturumunda canlı izleme + uzaktan kontrol çalışıyor
- [ ] `sudo apt remove optimuslock` temiz kaldırıyor
