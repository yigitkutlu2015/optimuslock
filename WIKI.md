# OptimusLock Wiki

OptimusLock; BT sınıfları için **Windows** ve **Pardus** üzerinde çalışan,
Supabase ile yönetilen bir bilgisayar izleme ve yönetim sistemidir.
Aynı hesap altında üç masaüstü programı ve iki mobil uygulama bulunur:

| Program | Windows | Pardus / Debian | Görev |
|---|---|---|---|
| **OptimusLock** (sınıf yönetimi) | `OptimusLock Setup 1.0.0.exe` | `optimuslock_1.0.0_amd64.deb` | Öğretmen ve öğrenci rolleri; canlı ekran, kilit, engelleme, dosya paylaşımı |
| **OptimusLock Yönetim** (ana program) | `OptimusLock Yönetim Setup 1.0.0.exe` | `optimuslock-yonetim_1.0.0_amd64.deb` | Öğrenci listesi, e-Okul aktarımı, nöbet, pano duyuruları, ortak ayarlar |
| **OptimusLock Dijital Pano** | `OptimusLock Pano Setup 1.0.0.exe` | `optimuslock-pano_1.0.0_amd64.deb` | Sınıf/koridor ekranları için tam ekran pano |
| **OptimusLock Mobil** | — | `OptimusLock-Mobil-1.0.0.apk` | Öğretmen mobil uygulaması (QR ile cihaz ekleme, ders programı, yoklama) |
| **OptimusLock Veli** | — | `OptimusLock-Veli-1.0.0.apk` | Veli girişi (öğrenci kodu + PIN), yoklama/devamsızlık ve duyurular |

## 1. Kurulum

### Windows

Her program ayrı bir NSIS kurulum dosyasıdır. Kurulum **kullanıcı başına**
`%LOCALAPPDATA%\Programs\...` altına yapılır; yönetici izni (UAC) istemez.
Masaüstü ve Başlat Menüsü kısayolları otomatik oluşturulur.

Sessiz kurulum: `Setup.exe /S` · Farklı klasör: `Setup.exe /D=C:\OptimusLock`

### Pardus 25 / 23 (APT deposu)

```bash
echo 'deb [trusted=yes] https://optimuslock.netlify.app/apt pardus main' \
  | sudo tee /etc/apt/sources.list.d/optimuslock.list
sudo apt update
sudo apt install optimuslock optimuslock-yonetim optimuslock-pano
```

- Depo standart `dists/pardus/main/binary-amd64/` düzenindedir.
- Üç paket de **fat** paketlerdir: Qt6 kütüphaneleri ve eklentileri paketin
  içindedir, hedef sistemde Qt6 kurulu olması gerekmez.
- Pardus 25 = Debian 13 (trixie), Pardus 23 = Debian 12 (bookworm); Debian 12'de
  derlenen paket her ikisinde de çalışır (glibc 2.36 ≤ 2.41).
- Tek tek kurulum: `sudo apt install ./optimuslock-pano_1.0.0_amd64.deb`

## 2. İlk açılış ve bağlantı

Tüm programlar aynı Supabase projesine ve aynı kurum koduna bağlanır.
Bağlantı bilgileri (Supabase adresi, anonim anahtar, kurum kodu)

- ortam değişkenleri (`OPTIMUSLOCK_URL`, `OPTIMUSLOCK_ANON_KEY`),
- `optimuslock-kurulum.json` dosyası (panodan indirilir) veya
- **Yönetim → Ayarlar** sekmesi

üzerinden verilir. **Yönetim → Ayarlar**'daki değişiklikler anında geçerlidir.

## 3. Yönetim programı (ana program)

### 3.1 Öğrenciler

- Öğrenci ekleme, düzenleme, silme; sınıf, ad soyad, veli adı/telefonu,
  TC kimlik numarası, öğrenci numarası, **veli kodu** ve isteğe bağlı PIN.
- **Veli Kodu Üret**: 8 haneli yeni bir kod üretir ve ekranda gösterir.
- PIN 4–6 hanedir ve SHA-256 özeti olarak saklanır; kaldırmak için
  düzenleme penceresinde **"PIN'i kaldır"** işaretlenir.

### 3.2 e-Okul'dan tek seferde aktarım

1. **Yönetim → Öğrenciler → "e-Okul'dan Aktar…"**
2. e-Okul'da sınıf listesini açıp tabloyu kopyalayın (Ctrl+C), açılan pencereye
   yapıştırın (Ctrl+V).
3. Program sekmeli (TSV), noktalı virgüllü veya virgüllü listeleri tanır.
   Başlık satırı varsa sütunları başlıktan eşleştirir: **Sıra No, TC Kimlik No,
   Adı, Soyadı, Şube**.
4. Önizlemede ad, sınıf ve numarayı kontrol edin; **"Aktar"** düğmesine basın.
5. `sinif | ogrenci_no` çifti aynı olan kayıtlar atlanır (tekrar aktarım güvenli).
   İstenirse her yeni öğrenci için veli kodu otomatik üretilir.

Aktarılan alanlar: `ad_soyad`, `sinif`, `ogrenci_no`, `tc_no`, `veli_kodu`
(ve seçiliyse `veli_adi`, `veli_tel`).

### 3.3 Nöbet sistemi

- **Nöbet** sekmesinde öğretmenler eklenir (ad soyad, branş, nöbete girer).
- Sıra numarasını değiştirmek için **↑ / ↓** düğmeleri kullanılır.
- Bir tarih seçilip **"Otomatik Dağıt"** denince o gün zaten görevli olmayan
  aktif öğretmenler sırayla (döngüsel) görevlendirilir.
- Günlük görev sayısı `nobet.gunluk` (varsayılan 2), görev yeri `nobet.yer`
  (varsayılan "Giriş") ortak ayarından okunur; `nobet.son_index` sıradaki
  öğretmeni tutar.
- Tekil görev silinebilir veya bir tarihin tüm görevleri **"Tarihi Temizle"**
  ile kaldırılır.

### 3.4 Dijital pano duyuruları

**Yönetim → Pano Duyuruları** bölümünde duyuru eklenir/düzenlenir/silinir:

| Alan | Açıklama |
|---|---|
| Başlık / Metin | Panoda görünen duyuru içeriği |
| Tip | `genel` (#334155), `etkinlik` (#2563EB), `yemek` (#F59E0B), `acil` (#DC2626), `ders` (#059669) |
| Sıra | Küçük sayı önce gösterilir |
| Başlangıç / Bitiş | İsteğe bağlı tarih aralığı (boş = her zaman) |
| Aktif | Pasif duyurular panoda gösterilmez |

### 3.5 Ortak ayarlar (`ayarlar` tablosu)

Bütün programların okuduğu `kurum_kodu + anahtar → değer` kayıtlarıdır.
**"Önerilenleri Ekle"** düğmesi şu satırları önerir:

- `pano.okul_adi` — panonun üst başlığında görünen okul adı
- `nobet.yer` — otomatik nöbet dağıtımında kullanılan görev yeri
- `nobet.gunluk` — otomatik nöbet dağıtımında günlük görev sayısı

## 4. Dijital Pano

- İlk açılışta **kurum kodu** sorulur; ayarlar `QSettings("OptimusLock","Pano")`
  altında saklanır.
- Pencere çerçevesiz ve tam ekrandır, arka plan `#0F172A`'dır; **Ctrl+Q**
  ile kapatılır.
- Üstte büyük saat ve **Türkçe uzun tarih** (ör. "25 Aralık 2026 Cuma").
- Ortada `ders_programi` tablosundan (gün 1–7, Pazar = 7) **içinde bulunulan
  ders** ve **sıradaki ders** gösterilir.
- Duyurular `pano_duyuru` tablosundan okunur, **10 saniyede bir** döner;
  tip renkleri yukarıdaki gibidir.
- Altta **günün yoklama özeti** bulunur (gelen / gelmeyen / toplam).
- Veriler **30 saniyede bir** yenilenir.
- Tek okul modunda (`pano.kurum_kodu` boşsa) tüm kurumun duyuruları okunur;
  doluysa yalnızca o kurum kodu filtrelenir.

## 5. Veritabanı şeması

Supabase SQL Düzenleyicisi'nde sırayla:

1. `supabase/schema.sql` — `devices`, `commands`, `blocklist`, `share_files`,
   `students`, `yoklama`, `etkinlik`, `ders_programi`, `veli_bildirim`,
   RLS politikaları, `optimuslock-shares` bucket'ı
2. `supabase/schema-ek.sql` — `students.tc_no`, `students.ogrenci_no`,
   `nobet_ogretmen`, `nobet_gorev`, `pano_duyuru`, `ayarlar` tabloları ve
   RLS politikaları

Her iki betik de idempotenttir; gerektiğinde tekrar çalıştırılabilir.

## 6. Geliştirme ve derleme

### Windows (Qt 6.8.3 MinGW)

```powershell
cmake -S . -B C:\olbuild\OptimusLock-build -G Ninja `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64 `
  -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe
cmake --build C:\olbuild\OptimusLock-build --target OptimusLockYonetim OptimusLockPano
```

NSIS kurulumları: `installer\build_nsis.ps1` (sınıf yönetimi) ve
`installer\build_yardimci.ps1` (Yönetim + Pano).

### Linux (WSL Debian 12 / Pardus 25)

```bash
cmake -S . -B build-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux --target OptimusLock OptimusLockYonetim OptimusLockPano
linux/build_deb.sh          # optimuslock_1.0.0_amd64.deb (fat)
linux/build_deb_ek.sh hepsi # optimuslock-yonetim + optimuslock-pano (fat)
linux/make_repo.sh          # dist/apt (dists/ düzeni)
```

### Web sitesi

`web/index.html` tek dosyalık, dış bağımlılığı olmayan bir sitedir; derlenen
paketlerle aynı klasöre (`dist-deploy/`) kopyalanıp Netlify'a yayımlanır.

## 7. Sorun giderme

| Belirti | Çözüm |
|---|---|
| Pano açılışta kurum kodu soruyor | Yönetim'de kullanılan kurum kodunu girin; `optimuslock-kurulum.json` dosyasını pano bilgisayarına kopyalayabilirsiniz |
| Pano duyuruları boş | Duyuruların **Aktif** olduğundan ve tarih aralığının bugünü kapsadığından emin olun (`pano.kurum_kodu` doluysa kurum kodu eşleşmeli) |
| e-Okul aktarımı boş önizleme | Tabloyu sekmeli olarak kopyalayın; `Sınıf/Şube` sütununun listede olduğundan emin olun |
| Nöbet dağıtımı öğretmen atlamıyor | Öğretmenin **aktif** ve o gün zaten görevli olmaması gerekir; `nobet.gunluk` değerini kontrol edin |
| APT 404 veriyor | Kaynak satırında `.../apt pardus main` kullanın (eski `./` düzeni kaldırıldı) |
| Windows'ta canlı ekran gelmiyor | Güvenlik duvarında 5901 TCP portuna izin verin |
| Ekranı Paylaş'da öğrenci "Öğretmen ekranı bekleniyor" görüyor | Öğretmen bilgisayarının IP'si (cihaz listesinde) öğrencilerden erişilebilir olmalı; öğretmen ve öğrenci makinelerinin güvenlik duvarında 5901 TCP açık olmalı. Pencere klavyeyle kapatılamaz — öğretmen panelindeki **Ekranı Durdur** düğmesiyle kapanır |
| Veli/Mobil uygulamada `SocketFailed host lookup … errno = 7` | Eski APK'larda `INTERNET` izni yoktu; `AndroidManifest.xml`'e izin eklenip APK'lar yeniden derlendi. Güncel APK'yı (Veli `6fcabd36…`, Mobil `35f9abff…`) kurun |

## 8. İlgili bağlantılar

- Web sitesi: https://optimuslock.netlify.app
- Kaynak kod: https://github.com/yigitkutlu2015/optimuslock
- Pardus mağaza notları: [PARDUS-MAGAZA.md](PARDUS-MAGAZA.md)
