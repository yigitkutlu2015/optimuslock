import 'dart:convert';

import 'package:http/http.dart' as http;

/// Basit Supabase REST (PostgREST) istemcisi — API anahtarıyla çalışır.
/// Giriş yapıldıysa kullanıcı JWT'si (bearerToken) Authorization başlığında
/// kullanılır; böylece RLS kuralları oturum sahibini tanır.
class Sb {
  Sb(this.url, this.key);

  final String url;
  final String key;

  /// Giriş yapıldıysa Supabase Auth erişim jetonu (değilse anon anahtar).
  static String? bearerToken;

  Map<String, String> get _headers => {
        'apikey': key,
        'Authorization': 'Bearer ${bearerToken ?? key}',
        'Content-Type': 'application/json',
        'Prefer': 'return=representation',
      };

  // ------------------------------------------------------------------ Auth

  static Uri _tokenUri(String url, String grant) =>
      Uri.parse('$url/auth/v1/token?grant_type=$grant');

  static Map<String, String> _authHeaders(String key) => {
        'apikey': key,
        'Content-Type': 'application/json',
      };

  /// E-posta + şifre ile giriş yapar; {access_token, refresh_token} döner.
  static Future<Map<String, dynamic>> login(
      String url, String key, String email, String password) async {
    final r = await http.post(_tokenUri(url, 'password'),
        headers: _authHeaders(key),
        body: jsonEncode({'email': email.trim(), 'password': password}));
    final body = r.body.trim();
    if (r.statusCode >= 200 && r.statusCode < 300) {
      return jsonDecode(body) as Map<String, dynamic>;
    }
    throw Exception(authError(r.statusCode, body));
  }

  /// Yenileme jetonuyla oturumu tazeler.
  static Future<Map<String, dynamic>> refreshSession(
      String url, String key, String refreshToken) async {
    final r = await http.post(_tokenUri(url, 'refresh_token'),
        headers: _authHeaders(key),
        body: jsonEncode({'refresh_token': refreshToken}));
    final body = r.body.trim();
    if (r.statusCode >= 200 && r.statusCode < 300) {
      return jsonDecode(body) as Map<String, dynamic>;
    }
    throw Exception(authError(r.statusCode, body));
  }

  /// Kayıtlı jetonun hâlâ geçerli olduğunu doğrular (/auth/v1/user).
  static Future<bool> validSession(String url, String key, String token) async {
    final r = await http.get(Uri.parse('$url/auth/v1/user'),
        headers: {'apikey': key, 'Authorization': 'Bearer $token'});
    return r.statusCode >= 200 && r.statusCode < 300;
  }

  /// Giriş hatalarını Türkçeye çevirir.
  static String authError(int code, String body) {
    final t = body.toLowerCase();
    if (t.contains('invalid login credentials') || code == 400) {
      return 'E-posta veya şifre hatalı.';
    }
    if (t.contains('email not confirmed')) {
      return 'E-posta doğrulanmamış — e-postadaki linke tıklayın.';
    }
    if (code == 429) return 'Çok fazla deneme — bir süre sonra tekrar deneyin.';
    if (t.contains('failed to fetch') || t.contains('networkrequest')) {
      return 'Ağ hatası — internet bağlantınızı kontrol edin.';
    }
    if (code == 401) return 'Oturum geçersiz — yeniden giriş yapın.';
    return 'Giriş başarısız (HTTP $code).';
  }

  Uri _uri(String path) => Uri.parse('$url/rest/v1/$path');

  Future<dynamic> get(String path) async {
    final r = await http.get(_uri(path), headers: _headers);
    if (r.statusCode >= 200 && r.statusCode < 300) {
      final body = r.body.trim();
      return body.isEmpty ? <dynamic>[] : jsonDecode(body);
    }
    throw Exception(trError('HTTP ${r.statusCode}: ${r.body}'));
  }

  Future<dynamic> post(String path, Map<String, dynamic> body) async {
    final r = await http.post(_uri(path),
        headers: _headers, body: jsonEncode(body));
    if (r.statusCode >= 200 && r.statusCode < 300) {
      final b = r.body.trim();
      return b.isEmpty ? null : jsonDecode(b);
    }
    throw Exception(trError('HTTP ${r.statusCode}: ${r.body}'));
  }

  Future<dynamic> patch(String path, Map<String, dynamic> body) async {
    final r = await http.patch(_uri(path),
        headers: _headers, body: jsonEncode(body));
    if (r.statusCode >= 200 && r.statusCode < 300) {
      final b = r.body.trim();
      return b.isEmpty ? null : jsonDecode(b);
    }
    throw Exception(trError('HTTP ${r.statusCode}: ${r.body}'));
  }

  Future<void> del(String path) async {
    final r = await http.delete(_uri(path), headers: _headers);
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
  if (t.contains('23505') || t.contains('duplicate key')) {
    return 'Bu kayıt zaten var.';
  }
  if (t.contains('42501') || t.contains('permission')) {
    return 'İzin reddedildi — RLS kuralını kontrol edin.';
  }
  if (t.contains('timeout')) return 'Zaman aşımı — tekrar deneyin.';
  if (t.contains('http 404')) return 'Sunucu bulunamadı (404).';
  if (t.contains('http 401') || t.contains('http 403')) {
    return 'Yetkilendirme hatası — API anahtarını kontrol edin.';
  }
  return raw.length > 160 ? '${raw.substring(0, 160)}…' : raw;
}

/// Cihaz kaydı (devices satırı).
class Device {
  Device({
    required this.id,
    required this.name,
    required this.role,
    required this.os,
    required this.ip,
    required this.appVersion,
    required this.lastSeen,
    required this.locked,
    required this.taskGuard,
    required this.kurumKodu,
  });

  final String id;
  final String name;
  final String role;
  final String os;
  final String ip;
  final String appVersion;
  final DateTime? lastSeen;
  final bool locked;
  final bool taskGuard;
  final String kurumKodu;

  factory Device.fromJson(Map<String, dynamic> j) => Device(
        id: (j['id'] ?? '').toString(),
        name: (j['name'] ?? '').toString(),
        role: (j['role'] ?? '').toString(),
        os: (j['os'] ?? '').toString(),
        ip: (j['ip'] ?? '').toString(),
        appVersion: (j['app_version'] ?? '').toString(),
        lastSeen: j['last_seen'] == null
            ? null
            : DateTime.tryParse(j['last_seen'].toString())?.toLocal(),
        locked: j['locked'] == true,
        taskGuard: j['task_guard'] == true,
        kurumKodu: (j['kurum_kodu'] ?? '').toString(),
      );

  /// Çevrimiçi: son görülme 35 saniyeden yeni.
  bool online([DateTime? now]) {
    if (lastSeen == null) return false;
    final n = now ?? DateTime.now();
    return n.difference(lastSeen!).inMilliseconds < 35000;
  }

  String onlineText([DateTime? now]) {
    if (lastSeen == null) return 'Hiç görülmedi';
    final n = now ?? DateTime.now();
    final s = n.difference(lastSeen!).inSeconds;
    if (s < 45) return 'Çevrimiçi';
    if (s < 90) return '1 dk önce';
    if (s < 3600) return '${s ~/ 60} dk önce';
    if (s < 86400) return '${s ~/ 3600} saat önce';
    return '${s ~/ 86400} gün önce';
  }
}

/// Öğrenci kaydı (students satırı).
class Student {
  Student({
    required this.id,
    required this.kurumKodu,
    required this.ad,
    this.sinif = '',
    this.veliAdi = '',
    this.veliTel = '',
    this.veliEmail = '',
    this.veliKod = '',
    this.veliPinHash = '',
    this.createdAt,
  });

  final String id;
  final String kurumKodu;
  final String ad;
  final String sinif;
  final String veliAdi;
  final String veliTel;
  final String veliEmail;
  final String veliKod;
  final String veliPinHash;
  final DateTime? createdAt;

  factory Student.fromJson(Map<String, dynamic> j) => Student(
        id: (j['id'] ?? '').toString(),
        kurumKodu: (j['kurum_kodu'] ?? '').toString(),
        ad: (j['ad'] ?? '').toString(),
        sinif: (j['sinif'] ?? '').toString(),
        veliAdi: (j['veli_adi'] ?? '').toString(),
        veliTel: (j['veli_tel'] ?? '').toString(),
        veliEmail: (j['veli_email'] ?? '').toString(),
        veliKod: (j['veli_kod'] ?? '').toString(),
        veliPinHash: (j['veli_pin_hash'] ?? '').toString(),
        createdAt: j['created_at'] == null
            ? null
            : DateTime.tryParse(j['created_at'].toString())?.toLocal(),
      );
}

/// Yoklama kaydı (yoklama satırı).
class YoklamaKaydi {
  YoklamaKaydi({
    required this.id,
    required this.kurumKodu,
    required this.studentId,
    required this.tarih,
    this.dersId = '',
    this.durum = 'var',
    this.alan = '',
    this.notlar = '',
    this.updatedAt,
  });

  final String id;
  final String kurumKodu;
  final String studentId;

  /// 'YYYY-MM-DD' (PostgREST tarih biçimi).
  final String tarih;
  final String dersId;
  final String durum;
  final String alan;
  final String notlar;
  final DateTime? updatedAt;

  factory YoklamaKaydi.fromJson(Map<String, dynamic> j) => YoklamaKaydi(
        id: (j['id'] ?? '').toString(),
        kurumKodu: (j['kurum_kodu'] ?? '').toString(),
        studentId: (j['student_id'] ?? '').toString(),
        tarih: (j['tarih'] ?? '').toString(),
        dersId: (j['ders_id'] ?? '').toString(),
        durum: (j['durum'] ?? 'var').toString(),
        alan: (j['alan'] ?? '').toString(),
        notlar: (j['notlar'] ?? '').toString(),
        updatedAt: j['updated_at'] == null
            ? null
            : DateTime.tryParse(j['updated_at'].toString())?.toLocal(),
      );
}

/// Etkinlik kaydı (etkinlik satırı).
class EtkinlikKaydi {
  EtkinlikKaydi({
    required this.id,
    required this.kurumKodu,
    required this.studentId,
    required this.tarih,
    this.dersId = '',
    this.puan = 3,
    this.baslik = '',
    this.notlar = '',
    this.alan = '',
  });

  final String id;
  final String kurumKodu;
  final String studentId;

  /// 'YYYY-MM-DD' (PostgREST tarih biçimi).
  final String tarih;
  final String dersId;
  final int puan;
  final String baslik;
  final String notlar;
  final String alan;

  factory EtkinlikKaydi.fromJson(Map<String, dynamic> j) => EtkinlikKaydi(
        id: (j['id'] ?? '').toString(),
        kurumKodu: (j['kurum_kodu'] ?? '').toString(),
        studentId: (j['student_id'] ?? '').toString(),
        tarih: (j['tarih'] ?? '').toString(),
        dersId: (j['ders_id'] ?? '').toString(),
        puan: int.tryParse('${j['puan']}') ?? 3,
        baslik: (j['baslik'] ?? '').toString(),
        notlar: (j['notlar'] ?? '').toString(),
        alan: (j['alan'] ?? '').toString(),
      );
}

/// Ders programı satırı (ders_programi).
class DersSatiri {
  DersSatiri({
    required this.id,
    required this.kurumKodu,
    required this.sinif,
    required this.gun,
    required this.baslangic,
    required this.bitis,
    required this.dersAdi,
    this.ogretmen = '',
    this.sira = 0,
  });

  final String id;
  final String kurumKodu;
  final String sinif;

  /// 1 = Pazartesi … 7 = Pazar.
  final int gun;

  /// 'HH:MM:SS' ya da 'HH:MM' (PostgREST saat biçimi).
  final String baslangic;
  final String bitis;
  final String dersAdi;
  final String ogretmen;
  final int sira;

  factory DersSatiri.fromJson(Map<String, dynamic> j) => DersSatiri(
        id: (j['id'] ?? '').toString(),
        kurumKodu: (j['kurum_kodu'] ?? '').toString(),
        sinif: (j['sinif'] ?? '').toString(),
        gun: int.tryParse('${j['gun']}') ?? 1,
        baslangic: (j['baslangic'] ?? '').toString(),
        bitis: (j['bitis'] ?? '').toString(),
        dersAdi: (j['ders_adi'] ?? '').toString(),
        ogretmen: (j['ogretmen'] ?? '').toString(),
        sira: int.tryParse('${j['sira']}') ?? 0,
      );
}

/// Veli bildirimi (veli_bildirim satırı).
class VeliBildirim {
  VeliBildirim({
    required this.id,
    required this.kurumKodu,
    required this.studentId,
    required this.tip,
    required this.baslik,
    required this.icerik,
    this.okundu = false,
    this.createdAt,
  });

  final String id;
  final String kurumKodu;
  final String studentId;
  final String tip;
  final String baslik;
  final String icerik;
  final bool okundu;
  final DateTime? createdAt;

  factory VeliBildirim.fromJson(Map<String, dynamic> j) => VeliBildirim(
        id: (j['id'] ?? '').toString(),
        kurumKodu: (j['kurum_kodu'] ?? '').toString(),
        studentId: (j['student_id'] ?? '').toString(),
        tip: (j['tip'] ?? '').toString(),
        baslik: (j['baslik'] ?? '').toString(),
        icerik: (j['icerik'] ?? '').toString(),
        okundu: j['okundu'] == true,
        createdAt: j['created_at'] == null
            ? null
            : DateTime.tryParse(j['created_at'].toString())?.toLocal(),
      );
}
