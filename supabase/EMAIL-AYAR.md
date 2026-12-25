# Supabase Onay E-postaları — Kendi E-postanızla Gönderim

> **Durum (22 Aralık 2026): Özel SMTP KAPATILDI — varsayılan ayarlara dönüldü.**
>
> | Alan | Değer |
> |---|---|
> | Custom SMTP | ❌ **Kapalı** (önce açıldı, sonra kapatıldı) |
> | Site URL | `http://localhost:3000` (varsayılana döndürüldü) |
> | Confirm email | ✅ Açık |
>
> **Neden kapatıldı?** Outlook SMTP gidiş-dönüşü ~11 sn sürüyor; Supabase
> gateway'i 10 sn'de kesince kayıt istekleri siteye **HTTP 504** olarak
> dönüyordu (kayıt arka planda oluşuyor, e-posta ise hiç ulaşmadı).
>
> **Özel SMTP'yi tekrar açmak isterseniz** aşağıdaki adımlar geçerlidir.
> Bu sefer sorun yaşamamak için: hesabın **onaylı** olması gerekmez —
> yeni kayıtlarda 504 görünse bile `user_confirmation_requested` loglanır
> ve kayıt oluşur. E-postanın ulaştığını gelen kutusundan doğrulayın.

Öğretmenler web sitesinden kayıt olduğunda Supabase bir **onay e-postası**
gönderir. Varsayılan Supabase SMTP sunucusu:

- yalnızca **proje ekibindeki** adreslere gönderir (diğerleri *"Email address
  not authorized"* hatası alır),
- saatte en fazla **2 mesaj** gönderir.

Bu nedenle kendi e-postanızla (Outlook/Hotmail) özel SMTP tanımlanmalıdır.
Ücretsiz planda çalışır; etkinleştirildikten sonra limit **30 mesaj/saat**'e
çıkar.

> **Gönderici adresi:** aşağıdaki adımlarda `<EPOSTA_ADRESINIZ>` yerine kendi
> e-posta adresinizi yazın (örn. `ad.soyad@hotmail.com`). Onay e-postaları bu
> adresten gelir.

## Adım 1 — Outlook için uygulama şifresi

Normal şifreniz Supabase'e verilemez; Microsoft **uygulama şifresi** ister:

1. <https://account.microsoft.com> → **Güvenlik** → **Gelişmiş güvenlik seçenekleri**
2. **İki adımlı doğrulamayı** açın (açık değilse)
3. **Uygulama şifreleri** → yeni bir şifre oluşturun (örn. `optimuslock-supabase`)
4. Çıkan 16 haneli şifreyi kopyalayın (bir daha görünmez)

> Microsoft hesabı için uygulama şifresi bağlantısı görünmüyorsa:
> <https://account.microsoft.com/account#advanced> → *Uygulama şifresi*.

## Adım 2 — Supabase'de özel SMTP

1. <https://supabase.com/dashboard/project/_/auth/smtp> adresini açın
   (Dashboard → **Authentication → SMTP settings**)
2. **Authenticate emails using your own SMTP server** seçeneğini etkinleştirin
3. Alanları doldurun:

| Alan | Değer |
|---|---|
| **Sender Email** (From) | `<EPOSTA_ADRESINIZ>` |
| **Sender Name** | `OptimusLock` |
| **SMTP Host** | `smtp.office365.com` |
| **SMTP Port** | `587` |
| **SMTP User** | `<EPOSTA_ADRESINIZ>` |
| **SMTP Pass** | Adım 1'deki uygulama şifresi |
| **Admin Email** | `<EPOSTA_ADRESINIZ>` |

4. **Save** deyin.

> **Alternatif (Management API):** Dashboard'a girmeden de kurulabilir —
> <https://supabase.com/dashboard/account/tokens> adresinden PAT alıp:
>
> ```bash
> export SUPABASE_ACCESS_TOKEN="pat_..."
> export PROJECT_REF="pouwakodeprohcipguyr"
> curl -X PATCH "https://api.supabase.com/v1/projects/$PROJECT_REF/config/auth" \
>   -H "Authorization: Bearer $SUPABASE_ACCESS_TOKEN" \
>   -H "Content-Type: application/json" \
>   -d '{
>     "external_email_enabled": true,
>     "mailer_autoconfirm": false,
>     "smtp_admin_email": "<EPOSTA_ADRESINIZ>",
>     "smtp_host": "smtp.office365.com",
>     "smtp_port": "587",
>     "smtp_user": "<EPOSTA_ADRESINIZ>",
>     "smtp_pass": "<UYGULAMA_SIFRESI>",
>     "smtp_sender_name": "OptimusLock"
>   }'
> ```

## Adım 3 — Site URL ve onay ayarları

1. Dashboard → **Authentication → URL Configuration**:
   - **Site URL**: `https://optimuslock.netlify.app/`
   - (Yerel test için **Redirect URLs** alanına
     `http://localhost:*` ekleyebilirsiniz)
2. Dashboard → **Authentication → Providers → Email**:
   - **Confirm email** açık olmalı (kayıt sonrası onay linki gönderilir)

## Adım 4 — Test

1. Web sitesinde **Kayıt Ol** bölümüne test bir e-posta ile kayıt açın
2. Gelen kutunuzu (ve **Spam/İstenmeyen** klasörünü) kontrol edin
3. Gelen onay bağlantısına tıklayın — hesap doğrulanmalıdır

## Sorun giderme

| Belirti | Çözüm |
|---|---|
| *Email address not authorized* | Özel SMTP henüz etkinleştirilmemiş (Adım 2) |
| Mail hiç gelmiyor | Uygulama şifresini kontrol edin; Outlook'ta 2FA/uygulama şifresi zorunlu |
| Spam'e düşüyor | Gönderici adı `OptimusLock` olarak sabit; ilk gönderimlerde spam klasörüne bakın |
| *rate limit* hatası | Ücretsiz planda saatte 30 mesaj — Dashboard → Authentication → Rate Limits |
| Onay linki yanlış adrese gidiyor | Site URL'i kontrol edin (Adım 3) |

## Not

- Uygulama şifresini yalnızca Supabase'e girin; başka yerde paylaşmayın.
- Bu ayar **projeye özeldir**; `pouwakodeprohcipguyr` projesi için yapılır.
- Şifreyi unutursanız Microsoft hesabından yeni bir uygulama şifresi üretip
  Supabase'deki SMTP Pass alanını güncellemeniz yeterlidir.
