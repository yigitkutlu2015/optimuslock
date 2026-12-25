import 'package:shared_preferences/shared_preferences.dart';

/// Veli uygulaması yapılandırması: Supabase bağlantısı ve giriş yapılmış
/// öğrencinin bilgileri. SharedPreferences'a yazılır; böylece uygulama
/// her açılışta aynı öğrenciyle devam eder.
class AppCfg {
  static const defaultUrl = 'https://pouwakodeprohcipguyr.supabase.co';
  static const defaultKey = 'sb_publishable_PYAfvJn45qwAhAULXfoOZQ_ii4u5FqB';

  String url = defaultUrl;
  String key = defaultKey;

  String studentId = ''; // giriş yapılmış öğrencinin kimliği
  String kk = ''; // kurum kodu
  String ad = ''; // öğrencinin adı soyadı

  bool get hasCloud => url.isNotEmpty && key.isNotEmpty;
  bool get isLoggedIn => studentId.isNotEmpty;

  static Future<AppCfg> load() async {
    final p = await SharedPreferences.getInstance();
    final c = AppCfg();
    c.url = p.getString('url') ?? defaultUrl;
    c.key = p.getString('key') ?? defaultKey;
    c.studentId = p.getString('sid') ?? '';
    c.kk = p.getString('kk') ?? '';
    c.ad = p.getString('ad') ?? '';
    return c;
  }

  Future<void> save() async {
    final p = await SharedPreferences.getInstance();
    await p.setString('url', url);
    await p.setString('key', key);
    await p.setString('sid', studentId);
    await p.setString('kk', kk);
    await p.setString('ad', ad);
  }

  /// Oturum bilgilerini siler (çıkış) — bağlantı ayarları korunur.
  Future<void> clearSession() async {
    studentId = '';
    kk = '';
    ad = '';
    final p = await SharedPreferences.getInstance();
    await p.remove('sid');
    await p.remove('kk');
    await p.remove('ad');
  }
}
