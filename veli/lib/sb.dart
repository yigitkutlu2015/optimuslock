import 'dart:convert';

import 'package:crypto/crypto.dart';
import 'package:http/http.dart' as http;

/// Basit Supabase REST (PostgREST) istemcisi — yayılabilir (publishable)
/// API anahtarıyla çalışır. Veli oturumu olduğu için RLS kuralları anon
/// anahtara tam erişim verir; ayrıca Authorization gerekmez.
class Sb {
  Sb(this.url, this.key);

  final String url;
  final String key;

  Map<String, String> get _headers => {
        'apikey': key,
        'Authorization': 'Bearer $key',
        'Content-Type': 'application/json',
      };

  Uri _uri(String path) => Uri.parse('$url/rest/v1/$path');

  Future<dynamic> get(String path) async {
    final r = await http.get(_uri(path), headers: _headers);
    if (r.statusCode >= 200 && r.statusCode < 300) {
      final body = r.body.trim();
      return body.isEmpty ? <dynamic>[] : jsonDecode(body);
    }
    throw Exception(trError('HTTP ${r.statusCode}: ${r.body}'));
  }

  /// PATCH (kayıt güncelleme) — örn. bildirimi okundu işaretleme.
  Future<void> patch(String path, Map<String, dynamic> body) async {
    final r = await http.patch(_uri(path),
        headers: {..._headers, 'Prefer': 'return=representation'},
        body: jsonEncode(body));
    if (r.statusCode >= 200 && r.statusCode < 300) return;
    throw Exception(trError('HTTP ${r.statusCode}: ${r.body}'));
  }
}

/// Sunucu hatalarını Türkçeye çevirir.
String trError(String raw) {
  final t = raw.toLowerCase();
  if (t.contains('failed to fetch') || t.contains('networkrequest')) {
    return 'Ağ hatası — internet bağlantınızı kontrol edin.';
  }
  if (t.contains('42501') || t.contains('permission')) {
    return 'İzin reddedildi — sunucu bağlantısını kontrol edin.';
  }
  if (t.contains('timeout')) return 'Zaman aşımı — tekrar deneyin.';
  if (t.contains('http 404')) return 'Sunucu bulunamadı (404).';
  if (t.contains('http 401') || t.contains('http 403')) {
    return 'Yetkilendirme hatası — API anahtarını kontrol edin.';
  }
  return raw.length > 160 ? '${raw.substring(0, 160)}…' : raw;
}

/// Verilen metnin SHA-256 özetini (küçük harf onaltılık) üretir;
/// öğrenci tablosundaki `veli_pin_hash` ile karşılaştırılır.
String sha256Hex(String text) =>
    sha256.convert(utf8.encode(text)).toString();

/// Öğrenci (students satırı).
class Ogrenci {
  Ogrenci({
    required this.id,
    required this.kurumKodu,
    required this.ad,
    required this.sinif,
    required this.veliPinHash,
  });

  final String id;
  final String kurumKodu;
  final String ad;
  final String sinif;
  final String veliPinHash;

  factory Ogrenci.fromJson(Map<String, dynamic> j) => Ogrenci(
        id: (j['id'] ?? '').toString(),
        kurumKodu: (j['kurum_kodu'] ?? '').toString(),
        ad: (j['ad'] ?? '').toString(),
        sinif: (j['sinif'] ?? '').toString(),
        veliPinHash: (j['veli_pin_hash'] ?? '').toString().trim(),
      );
}

/// Bildirim (veli_bildirim satırı).
class Bildirim {
  Bildirim({
    required this.id,
    required this.tip,
    required this.baslik,
    required this.icerik,
    required this.okundu,
    required this.createdAt,
  });

  final String id;
  final String tip; // yoklama | etkinlik | genel
  final String baslik;
  final String icerik;
  bool okundu;
  final DateTime? createdAt;

  factory Bildirim.fromJson(Map<String, dynamic> j) => Bildirim(
        id: (j['id'] ?? '').toString(),
        tip: (j['tip'] ?? 'genel').toString(),
        baslik: (j['baslik'] ?? '').toString(),
        icerik: (j['icerik'] ?? '').toString(),
        okundu: j['okundu'] == true,
        createdAt: j['created_at'] == null
            ? null
            : DateTime.tryParse(j['created_at'].toString())?.toLocal(),
      );
}

/// Yoklama kaydı (yoklama satırı).
class YoklamaKayit {
  YoklamaKayit({
    required this.id,
    required this.tarih,
    required this.durum,
    required this.alan,
    required this.notlar,
  });

  final String id;
  final DateTime tarih; // 'YYYY-MM-DD'
  final String durum; // var | yok | gec | izinli
  final String alan;
  final String notlar;

  factory YoklamaKayit.fromJson(Map<String, dynamic> j) => YoklamaKayit(
        id: (j['id'] ?? '').toString(),
        tarih: DateTime.tryParse((j['tarih'] ?? '').toString()) ??
            DateTime.fromMillisecondsSinceEpoch(0),
        durum: (j['durum'] ?? '').toString(),
        alan: (j['alan'] ?? '').toString(),
        notlar: (j['notlar'] ?? '').toString(),
      );
}

/// Etkinlik puanı (etkinlik satırı).
class EtkinlikKayit {
  EtkinlikKayit({
    required this.tarih,
    required this.puan,
    required this.baslik,
  });

  final DateTime tarih;
  final int puan; // 0..5
  final String baslik;

  factory EtkinlikKayit.fromJson(Map<String, dynamic> j) => EtkinlikKayit(
        tarih: DateTime.tryParse((j['tarih'] ?? '').toString()) ??
            DateTime.fromMillisecondsSinceEpoch(0),
        puan: int.tryParse((j['puan'] ?? 0).toString()) ?? 0,
        baslik: (j['baslik'] ?? '').toString(),
      );
}

/// Ders programı satırı (ders_programi).
class DersKayit {
  DersKayit({
    required this.gun,
    required this.baslangic,
    required this.bitis,
    required this.dersAdi,
    required this.ogretmen,
    required this.sinif,
    required this.sira,
  });

  final int gun; // 1=Pazartesi … 7=Pazar
  final String baslangic; // 'HH:MM:SS'
  final String bitis;
  final String dersAdi;
  final String ogretmen;
  final String sinif;
  final int sira;

  factory DersKayit.fromJson(Map<String, dynamic> j) => DersKayit(
        gun: int.tryParse((j['gun'] ?? 1).toString()) ?? 1,
        baslangic: (j['baslangic'] ?? '').toString(),
        bitis: (j['bitis'] ?? '').toString(),
        dersAdi: (j['ders_adi'] ?? '').toString(),
        ogretmen: (j['ogretmen'] ?? '').toString(),
        sinif: (j['sinif'] ?? '').toString(),
        sira: int.tryParse((j['sira'] ?? 0).toString()) ?? 0,
      );

  /// '08:30:00' → '08:30'
  static String saatKisalt(String v) => v.length >= 5 ? v.substring(0, 5) : v;
}

const kGunAdlari = [
  'Pazartesi',
  'Salı',
  'Çarşamba',
  'Perşembe',
  'Cuma',
  'Cumartesi',
  'Pazar',
];

/// 1..7 gün numarasını Türkçe adına çevirir.
String gunAdi(int gun) => kGunAdlari[(gun.clamp(1, 7)) - 1];

/// Durum kodunu Türkçe etikete çevirir (var → Var …).
String durumEtiketi(String durum) {
  switch (durum) {
    case 'var':
      return 'Var';
    case 'yok':
      return 'Yok';
    case 'gec':
      return 'Geç';
    case 'izinli':
      return 'İzinli';
    default:
      return durum;
  }
}

/// 'az önce', '5 dk önce', '2 saat önce', '3 gün önce', '12.03.2026'
String golgeZaman(DateTime? t) {
  if (t == null) return '';
  final s = DateTime.now().difference(t).inSeconds;
  if (s < 60) return 'az önce';
  if (s < 3600) return '${s ~/ 60} dk önce';
  if (s < 86400) return '${s ~/ 3600} saat önce';
  if (s < 604800) return '${s ~/ 86400} gün önce';
  return '${t.day.toString().padLeft(2, '0')}.'
      '${t.month.toString().padLeft(2, '0')}.${t.year}';
}

/// '2026-03-12' → '12 Mart Perşembe'
String tarihAdi(DateTime t) {
  const aylar = [
    'Ocak', 'Şubat', 'Mart', 'Nisan', 'Mayıs', 'Haziran',
    'Temmuz', 'Ağustos', 'Eylül', 'Ekim', 'Kasım', 'Aralık',
  ];
  final gun = kGunAdlari[t.weekday - 1];
  return '${t.day} ${aylar[t.month - 1]} $gun';
}

/// '2026-03-12' → '12.03.2026'
String tarihKisa(DateTime t) =>
    '${t.day.toString().padLeft(2, '0')}.'
    '${t.month.toString().padLeft(2, '0')}.${t.year}';
