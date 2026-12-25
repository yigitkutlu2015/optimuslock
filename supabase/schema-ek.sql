-- ============================================================
-- OptimusLock — Şema Eklentisi v1.1 (25.12.2026)
-- Yeni modüller: Öğretmen Nöbet Sistemi, Dijital Pano,
-- Ortak Ayarlar (Ana Program) ve e-Okul öğrenci aktarımı.
-- Mevcut schema.sql'in üzerine güvenle çalışır (idempotent).
-- ============================================================

-- ---------- e-Okul aktarımı için öğrenci kolonları ----------
-- e-Okul sınıf listesinden aktarımda tekilleştirme ve
-- yeniden aktarımda güncelleme için kullanılır.
alter table public.students add column if not exists tc_no     text;
alter table public.students add column if not exists ogrenci_no text;
create index if not exists students_ogrenci_no_idx
    on public.students (kurum_kodu, sinif, ogrenci_no);

-- ---------- Öğretmen Nöbet Sistemi ----------
create table if not exists public.nobet_ogretmen (
    id          uuid primary key default gen_random_uuid(),
    kurum_kodu  text,
    ad          text not null,                  -- öğretmen adı soyadı
    brans       text default '',                -- branş
    sira        int default 0,                  -- nöbet sırası (otomatik dağıtımda)
    aktif       boolean default true,
    created_at  timestamptz default now()
);
create index if not exists nobet_ogretmen_kurum_idx
    on public.nobet_ogretmen (kurum_kodu, aktif, sira);

create table if not exists public.nobet_gorev (
    id           uuid primary key default gen_random_uuid(),
    kurum_kodu   text,
    tarih        date not null,                 -- görev tarihi
    ogretmen_id  uuid not null references public.nobet_ogretmen (id) on delete cascade,
    baslangic    text default '08:00',          -- 'HH:MM'
    bitis        text default '17:00',
    yer          text default '',               -- giriş, koridor, bahçe, kantin...
    notlar       text default '',
    created_at   timestamptz default now(),
    -- Bir öğretmen aynı tarih/saatte iki görevde olamaz
    unique (tarih, ogretmen_id, baslangic)
);
create index if not exists nobet_gorev_tarih_idx
    on public.nobet_gorev (kurum_kodu, tarih desc);

-- ---------- Dijital Pano duyuruları ----------
create table if not exists public.pano_duyuru (
    id          uuid primary key default gen_random_uuid(),
    kurum_kodu  text,
    baslik      text not null,
    icerik      text default '',
    tip         text not null default 'genel'
                check (tip in ('genel', 'etkinlik', 'yemek', 'acil', 'ders')),
    baslangic   date,                          -- yayınlanma başlangıcı (boşsa hep)
    bitis       date,                          -- bitişi (boşsa hep)
    aktif       boolean default true,
    sira        int default 0,
    created_at  timestamptz default now()
);
create index if not exists pano_duyuru_kurum_idx
    on public.pano_duyuru (kurum_kodu, aktif, sira);

-- ---------- Ortak Ayarlar (Ana Program bütün programları buradan yönetir) ----------
create table if not exists public.ayarlar (
    kurum_kodu  text not null,
    anahtar     text not null,                  -- örn. pano.okul_adi, nobet.gun_sayisi
    deger       text default '',
    guncelleme  timestamptz default now(),
    primary key (kurum_kodu, anahtar)
);

-- ============================================================
-- RLS — aynı anon-anahtar deseni (okul içi laboratuvar kullanımı)
-- ============================================================
alter table public.nobet_ogretmen enable row level security;
alter table public.nobet_gorev    enable row level security;
alter table public.pano_duyuru    enable row level security;
alter table public.ayarlar        enable row level security;

drop policy if exists "ol_nobet_ogretmen_all" on public.nobet_ogretmen;
create policy "ol_nobet_ogretmen_all" on public.nobet_ogretmen
    for all to anon, authenticated
    using (true) with check (true);

drop policy if exists "ol_nobet_gorev_all" on public.nobet_gorev;
create policy "ol_nobet_gorev_all" on public.nobet_gorev
    for all to anon, authenticated
    using (true) with check (true);

drop policy if exists "ol_pano_duyuru_all" on public.pano_duyuru;
create policy "ol_pano_duyuru_all" on public.pano_duyuru
    for all to anon, authenticated
    using (true) with check (true);

drop policy if exists "ol_ayarlar_all" on public.ayarlar;
create policy "ol_ayarlar_all" on public.ayarlar
    for all to anon, authenticated
    using (true) with check (true);
