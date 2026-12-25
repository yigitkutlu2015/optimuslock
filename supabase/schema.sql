-- ============================================================
-- OptimusLock — Supabase Şeması
-- Supabase panelinde SQL Editor ile bu dosyanın tamamını çalıştırın.
-- ============================================================

-- ---------- Kurumlar (web sitesinden kayıt olan okullar) ----------
-- Web sitesinde "Kayıt Ol" ile öğretmen hesabı (auth.users) açılır;
-- bu tablo hesabın kurum bilgisini tutar. Kodu öğretmen seçer.
create table if not exists public.kurumlar (
    id          uuid primary key references auth.users (id) on delete cascade,
    kod         text not null unique,        -- öğretmenin seçtiği kurum kodu
    ad          text not null,               -- kurum (okul) adı
    created_at  timestamptz default now()
);

alter table public.kurumlar enable row level security;

drop policy if exists "ol_kurum_owner" on public.kurumlar;
create policy "ol_kurum_owner" on public.kurumlar
    for all to authenticated
    using (auth.uid() = id) with check (auth.uid() = id);

-- ---------- Cihazlar (sınıftaki bilgisayarlar) ----------
create table if not exists public.devices (
    id              uuid primary key default gen_random_uuid(),
    name            text not null,
    role            text not null check (role in ('student', 'teacher')),
    os              text,
    app_version     text,
    ip              text,
    last_seen       timestamptz default now(),
    created_at      timestamptz default now(),
    task_guard      boolean not null default false,   -- görev yöneticisi engeli
    locked          boolean not null default false,   -- ekran kilidi
    web_block_count integer not null default 0,
    app_block_count integer not null default 0,
    kurum_kodu      text                          -- çok kiracılık: hangi okulun cihazı
);

create index if not exists devices_last_seen_idx on public.devices (last_seen desc);
create index if not exists devices_role_idx on public.devices (role);

-- ---------- Komutlar (öğretmen -> öğrenci) ----------
-- device_id null ise tüm cihazlara (broadcast) gönderilir.
create table if not exists public.commands (
    id           uuid primary key default gen_random_uuid(),
    device_id    uuid references public.devices (id) on delete cascade,
    type         text not null,          -- lock | unlock | taskguard | reload | send_file | message
    payload      jsonb not null default '{}'::jsonb,
    created_by   uuid references public.devices (id) on delete set null,
    status       text not null default 'pending'
                 check (status in ('pending', 'done', 'failed')),
    error        text,
    created_at   timestamptz default now(),
    completed_at timestamptz,
    kurum_kodu   text                      -- broadcast komutun hangi kuruma ait olduğu
);

create index if not exists commands_pending_idx
    on public.commands (status, created_at)
    where status = 'pending';
create index if not exists commands_device_idx on public.commands (device_id, created_at desc);

-- ---------- Engelleme listeleri ----------
create table if not exists public.blocklist (
    id         uuid primary key default gen_random_uuid(),
    kind       text not null check (kind in ('web', 'app')),
    value      text not null,            -- alan adı (ornek.com) veya dosya adı (oyun.exe)
    enabled    boolean not null default true,
    created_by uuid references public.devices (id) on delete set null,
    created_at timestamptz default now(),
    kurum_kodu text,                      -- çok kiracılık
    unique (kind, value)
);

-- ---------- Dosya paylaşımı kayıtları ----------
create table if not exists public.share_files (
    id            uuid primary key default gen_random_uuid(),
    file_name     text not null,
    storage_path  text not null,          -- optimuslock-shares bucket içindeki yol
    size          bigint,
    sender        uuid references public.devices (id) on delete set null,
    target_device uuid references public.devices (id) on delete set null, -- null = tümü
    created_at    timestamptz default now(),
    kurum_kodu    text                     -- çok kiracılık
);

-- ---------- Yoklama (öğretmen derste yoklama alır) ----------
create table if not exists public.students (
    id             uuid primary key default gen_random_uuid(),
    kurum_kodu     text,
    ad             text not null,              -- öğrenci adı soyadı
    sinif          text,                       -- sınıf / şube
    veli_adi       text,
    veli_tel       text,
    veli_email     text,
    veli_kod       text unique,                -- Veli uygulaması giriş kodu
    veli_pin_hash  text,                       -- sha256(veli_pin) hex; boşsa kod tek başına yeterli
    created_at     timestamptz default now()
);

create index if not exists students_kurum_idx on public.students (kurum_kodu, sinif, ad);

-- ---------- Yoklama kayıtları ----------
create table if not exists public.yoklama (
    id          uuid primary key default gen_random_uuid(),
    kurum_kodu  text,
    student_id  uuid not null references public.students (id) on delete cascade,
    tarih       date not null default current_date,
    ders_id     uuid,                          -- ders_programi.id (nullable)
    durum       text not null default 'var'
                check (durum in ('var', 'yok', 'gec', 'izinli')),
    alan        text,                          -- yoklamayı alan kişi
    notlar      text default '',
    created_at  timestamptz default now(),
    updated_at  timestamptz default now()
);

create unique index if not exists yoklama_ogrenci_tarih_idx
    on public.yoklama (student_id, tarih, coalesce(ders_id, '00000000-0000-0000-0000-000000000000'::uuid));
create index if not exists yoklama_kurum_idx on public.yoklama (kurum_kodu, tarih desc);

-- ---------- Etkinlik / katılım notları ----------
create table if not exists public.etkinlik (
    id          uuid primary key default gen_random_uuid(),
    kurum_kodu  text,
    student_id  uuid not null references public.students (id) on delete cascade,
    tarih       date not null default current_date,
    ders_id     uuid,
    puan        integer not null default 3 check (puan between 0 and 5),
    baslik      text default '',
    notlar      text default '',
    alan        text,
    created_at  timestamptz default now()
);

create index if not exists etkinlik_kurum_idx on public.etkinlik (kurum_kodu, tarih desc);

-- ---------- Ders programı ----------
create table if not exists public.ders_programi (
    id          uuid primary key default gen_random_uuid(),
    kurum_kodu  text,
    sinif       text default '',
    gun         integer not null check (gun between 1 and 7),  -- 1=Pazartesi ... 7=Pazar
    baslangic   time not null,
    bitis       time not null,
    ders_adi    text not null,
    ogretmen    text default '',
    sira        integer not null default 0,
    created_at  timestamptz default now()
);

create index if not exists ders_programi_kurum_idx
    on public.ders_programi (kurum_kodu, gun, baslangic);

-- ---------- Veli bildirimleri (gün sonunda yoklama/etkinlik özeti) ----------
create table if not exists public.veli_bildirim (
    id          uuid primary key default gen_random_uuid(),
    kurum_kodu  text,
    student_id  uuid not null references public.students (id) on delete cascade,
    tip         text not null default 'yoklama'
                check (tip in ('yoklama', 'etkinlik', 'genel')),
    baslik      text not null,
    icerik      text not null default '',
    okundu      boolean not null default false,
    created_at  timestamptz default now()
);

create index if not exists veli_bildirim_student_idx
    on public.veli_bildirim (student_id, created_at desc);

-- ---------- Mevcut kurulumlar için geçiş (güvenli, tekrar çalıştırılabilir) ----------
alter table public.devices     add column if not exists kurum_kodu text;
alter table public.commands    add column if not exists kurum_kodu text;
alter table public.blocklist   add column if not exists kurum_kodu text;
alter table public.share_files add column if not exists kurum_kodu text;

-- Akıllı Tahta / Duyurular özelliği kaldırıldı: eski tablo temizlenir.
drop table if exists public.duyurular;

-- Eski tek eşsizlik kısıtını çok kiracılı hale getir
alter table public.blocklist drop constraint if exists blocklist_kind_value_key;
alter table public.blocklist
    add constraint blocklist_kind_value_kurum_key unique (kind, value, kurum_kodu);

-- kurum_kodu index'leri (sütunlar eklendikten sonra güvenli)
create index if not exists devices_kurum_idx     on public.devices    (kurum_kodu);
create index if not exists commands_kurum_idx    on public.commands   (kurum_kodu);
create index if not exists blocklist_kurum_idx   on public.blocklist  (kurum_kodu);
create index if not exists share_files_kurum_idx on public.share_files (kurum_kodu);

-- NOT: Daha önce kaydedilmiş cihaz/liste satırlarında kurum_kodu boştur.
-- Öğretmenin kurum koduyla eşleşmesi için geriye dönük doldurma:
--   update public.devices     set kurum_kodu = 'OKUL-KODUNUZ' where kurum_kodu is null;
--   update public.blocklist   set kurum_kodu = 'OKUL-KODUNUZ' where kurum_kodu is null;
--   update public.share_files set kurum_kodu = 'OKUL-KODUNUZ' where kurum_kodu is null;

-- ============================================================
-- RLS (Row Level Security)
-- Uygulama anon anahtar ile çalıştığı için bu tablolarda
-- anon role'a tam erişim verilir. (Okul içi laboratuvar kullanımı)
-- ============================================================

alter table public.devices        enable row level security;
alter table public.commands       enable row level security;
alter table public.blocklist      enable row level security;
alter table public.share_files    enable row level security;
alter table public.students       enable row level security;
alter table public.yoklama        enable row level security;
alter table public.etkinlik       enable row level security;
alter table public.ders_programi  enable row level security;
alter table public.veli_bildirim  enable row level security;

drop policy if exists "ol_devices_all" on public.devices;
create policy "ol_devices_all" on public.devices
    for all to anon, authenticated
    using (true) with check (true);

drop policy if exists "ol_commands_all" on public.commands;
create policy "ol_commands_all" on public.commands
    for all to anon, authenticated
    using (true) with check (true);

drop policy if exists "ol_blocklist_all" on public.blocklist;
create policy "ol_blocklist_all" on public.blocklist
    for all to anon, authenticated
    using (true) with check (true);

drop policy if exists "ol_share_files_all" on public.share_files;
create policy "ol_share_files_all" on public.share_files
    for all to anon, authenticated
    using (true) with check (true);

drop policy if exists "ol_students_all" on public.students;
create policy "ol_students_all" on public.students
    for all to anon, authenticated
    using (true) with check (true);

drop policy if exists "ol_yoklama_all" on public.yoklama;
create policy "ol_yoklama_all" on public.yoklama
    for all to anon, authenticated
    using (true) with check (true);

drop policy if exists "ol_etkinlik_all" on public.etkinlik;
create policy "ol_etkinlik_all" on public.etkinlik
    for all to anon, authenticated
    using (true) with check (true);

drop policy if exists "ol_ders_programi_all" on public.ders_programi;
create policy "ol_ders_programi_all" on public.ders_programi
    for all to anon, authenticated
    using (true) with check (true);

drop policy if exists "ol_veli_bildirim_all" on public.veli_bildirim;
create policy "ol_veli_bildirim_all" on public.veli_bildirim
    for all to anon, authenticated
    using (true) with check (true);

-- ============================================================
-- Depolama (dosya paylaşımı bucket'i)
-- ============================================================

insert into storage.buckets (id, name, public)
values ('optimuslock-shares', 'optimuslock-shares', true)
on conflict (id) do nothing;

drop policy if exists "ol_shares_read" on storage.objects;
create policy "ol_shares_read" on storage.objects
    for select to anon, authenticated
    using (bucket_id = 'optimuslock-shares');

drop policy if exists "ol_shares_insert" on storage.objects;
create policy "ol_shares_insert" on storage.objects
    for insert to anon, authenticated
    with check (bucket_id = 'optimuslock-shares');

drop policy if exists "ol_shares_delete" on storage.objects;
create policy "ol_shares_delete" on storage.objects
    for delete to anon, authenticated
    using (bucket_id = 'optimuslock-shares');

-- ============================================================
-- Temiz yardımcı view: öğretmen ekranı için
-- ============================================================
create or replace view public.online_devices as
select *
from public.devices
where last_seen > now() - interval '35 seconds'
order by name;
