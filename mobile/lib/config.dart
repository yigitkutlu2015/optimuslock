import 'package:shared_preferences/shared_preferences.dart';

/// Uygulama yapılandırması: Supabase bağlantısı, kurum ve kayıtlı cihaz.
/// QR ile ya da elle kurulumda SharedPreferences'a yazılır.
class AppCfg {
  static const defaultUrl = 'https://pouwakodeprohcipguyr.supabase.co';
  static const defaultKey =
      'sb_publishable_PYAfvJn45qwAhAULXfoOZQ_ii4u5FqB';

  String url = defaultUrl;
  String key = defaultKey;
  String kk = ''; // kurum kodu
  String ka = ''; // kurum (okul) adı
  String deviceId = ''; // kayıtlı bilgisayarın kimliği
  String deviceName = ''; // kayıtlı bilgisayarın adı
  String role = '';
  String os = '';

  // Giriş (Supabase Auth) oturumu
  String email = '';
  String accessToken = '';
  String refreshToken = '';

  bool get hasCloud => url.isNotEmpty && key.isNotEmpty;
  bool get isSetup => kk.isNotEmpty && deviceId.isNotEmpty;
  bool get isLoggedIn => accessToken.isNotEmpty;

  static Future<AppCfg> load() async {
    final p = await SharedPreferences.getInstance();
    final c = AppCfg();
    c.url = p.getString('url') ?? defaultUrl;
    c.key = p.getString('key') ?? defaultKey;
    c.kk = p.getString('kk') ?? '';
    c.ka = p.getString('ka') ?? '';
    c.deviceId = p.getString('did') ?? '';
    c.deviceName = p.getString('dname') ?? '';
    c.role = p.getString('role') ?? '';
    c.os = p.getString('os') ?? '';
    c.email = p.getString('email') ?? '';
    c.accessToken = p.getString('access_token') ?? '';
    c.refreshToken = p.getString('refresh_token') ?? '';
    return c;
  }

  Future<void> save() async {
    final p = await SharedPreferences.getInstance();
    await p.setString('url', url);
    await p.setString('key', key);
    await p.setString('kk', kk);
    await p.setString('ka', ka);
    await p.setString('did', deviceId);
    await p.setString('dname', deviceName);
    await p.setString('role', role);
    await p.setString('os', os);
    await p.setString('email', email);
    await p.setString('access_token', accessToken);
    await p.setString('refresh_token', refreshToken);
  }

  Future<void> clear() async {
    final p = await SharedPreferences.getInstance();
    await p.remove('did');
    await p.remove('dname');
    await p.remove('kk');
    await p.remove('ka');
    await p.remove('role');
    await p.remove('os');
  }

  /// Oturum bilgilerini siler (çıkış).
  Future<void> clearSession() async {
    accessToken = '';
    refreshToken = '';
    final p = await SharedPreferences.getInstance();
    await p.remove('access_token');
    await p.remove('refresh_token');
  }
}

/// RFC4122 uyumlu rastgele UUID (v4) üretir.
String newUuid() {
  final r = DateTime.now().microsecondsSinceEpoch.toRadixString(36) +
      Object().hashCode.toRadixString(36);
  final bytes = List<int>.generate(16, (i) {
    final v = r.codeUnitAt(i % r.length) ^ (i * 37);
    return v & 0xff;
  });
  bytes[6] = (bytes[6] & 0x0f) | 0x40;
  bytes[8] = (bytes[8] & 0x3f) | 0x80;
  final h = bytes.map((b) => b.toRadixString(16).padLeft(2, '0')).join();
  return '${h.substring(0, 8)}-${h.substring(8, 12)}-${h.substring(12, 16)}-'
      '${h.substring(16, 20)}-${h.substring(20, 32)}';
}
