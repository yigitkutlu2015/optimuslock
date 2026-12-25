import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'scanner_page.dart';
import 'sb.dart';

/// İlk açılış kurulumu: QR ile bilgisayar ekleme ya da elle kayıt.
class SetupPage extends StatefulWidget {
  const SetupPage({super.key, required this.cfg, required this.onDone});

  final AppCfg cfg;
  final ValueChanged<AppCfg> onDone;

  @override
  State<SetupPage> createState() => _SetupPageState();
}

class _SetupPageState extends State<SetupPage> {
  bool _manual = false;
  bool _busy = false;

  // Elle kurulum alanları
  final _nameCtrl = TextEditingController();
  final _kkCtrl = TextEditingController();
  final _kaCtrl = TextEditingController();
  String _os = 'Windows';
  String _role = 'student';

  @override
  void dispose() {
    _nameCtrl.dispose();
    _kkCtrl.dispose();
    _kaCtrl.dispose();
    super.dispose();
  }

  void _snack(String text) {
    if (!mounted) return;
    ScaffoldMessenger.of(context)
      ..clearSnackBars()
      ..showSnackBar(SnackBar(content: Text(text)));
  }

  Future<void> _openScanner() async {
    final payload = await Navigator.of(context).push<Map<String, dynamic>>(
      MaterialPageRoute(builder: (_) => const ScannerPage()),
    );
    if (payload == null || !mounted) return;
    await _enroll(
      did: payload['did'] as String?,
      kk: (payload['kk'] ?? '').toString(),
      ka: (payload['ka'] ?? '').toString(),
      url: (payload['url'] ?? '').toString(),
      key: (payload['key'] ?? '').toString(),
      role: (payload['role'] ?? '').toString(),
      os: (payload['os'] ?? '').toString(),
    );
  }

  /// Cihazı (bilgisayarı) Supabase'e kaydeder ve yapılandırmayı saklar.
  Future<void> _enroll({
    required String? did,
    required String kk,
    required String ka,
    required String url,
    required String key,
    String role = '',
    String os = '',
  }) async {
    if (kk.isEmpty) {
      _snack('QR kodda kurum kodu bulunamadı. Elle kurulumu deneyin.');
      return;
    }
    await _register(
      did: did,
      name: null, // ad isteme ekranı açılır
      kk: kk,
      ka: ka,
      url: url,
      key: key,
      role: role,
      os: os,
    );
  }

  /// Ad isteme ekranını açar, sonra cihazı POST eder.
  Future<void> _register({
    required String? did,
    required String? name,
    required String kk,
    required String ka,
    required String url,
    required String key,
    String role = '',
    String os = '',
  }) async {
    final chosen = name ??
        await Navigator.of(context).push<String>(
          MaterialPageRoute(
            builder: (_) => _NamePrompt(
              suggested: _nameCtrl.text.trim(),
              kk: kk,
              ka: ka,
            ),
          ),
        );
    if (chosen == null || !mounted || chosen.isEmpty) return;

    setState(() => _busy = true);
    try {
      final sb = Sb(url.isNotEmpty ? url : AppCfg.defaultUrl,
          key.isNotEmpty ? key : AppCfg.defaultKey);
      final id = (did != null && did.isNotEmpty) ? did : newUuid();
      final body = <String, dynamic>{
        'id': id,
        'name': chosen,
        'role': role.isNotEmpty ? role : 'student',
        'os': os.isNotEmpty ? os : 'Bilinmiyor',
        'app_version': 'mobil-1.0',
        'ip': '',
        'last_seen': DateTime.now().toUtc().toIso8601String(),
        'task_guard': false,
        'locked': false,
        'kurum_kodu': kk,
      };
      await sb.post('devices', body);

      final c = widget.cfg;
      c.url = url.isNotEmpty ? url : AppCfg.defaultUrl;
      c.key = key.isNotEmpty ? key : AppCfg.defaultKey;
      c.kk = kk;
      c.ka = ka;
      c.deviceId = id;
      c.deviceName = chosen;
      c.role = body['role'] as String;
      c.os = body['os'] as String;
      await c.save();

      _snack('✓ $chosen kaydedildi.');
      widget.onDone(c);
    } catch (e) {
      _snack(e.toString().replaceFirst('Exception: ', ''));
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  Future<void> _manualRegister() async {
    final name = _nameCtrl.text.trim();
    final kk = _kkCtrl.text.trim().toUpperCase();
    final ka = _kaCtrl.text.trim();
    if (name.isEmpty) {
      _snack('Bilgisayar adını yazın.');
      return;
    }
    if (kk.isEmpty || kk.length < 3) {
      _snack('Kurum kodunu yazın (en az 3 karakter).');
      return;
    }
    await _register(
      did: null,
      name: name,
      kk: kk,
      ka: ka.isEmpty ? kk : ka,
      url: '',
      key: '',
      role: _role,
      os: _os,
    );
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      body: SafeArea(
        child: Center(
          child: SingleChildScrollView(
            padding: const EdgeInsets.all(24),
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 460),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  const Icon(Icons.school, size: 64, color: Color(0xFF2563EB)),
                  const SizedBox(height: 12),
                  Text(
                    'OptimusLock Mobil',
                    textAlign: TextAlign.center,
                    style: Theme.of(context)
                        .textTheme
                        .headlineSmall
                        ?.copyWith(fontWeight: FontWeight.bold),
                  ),
                  const SizedBox(height: 6),
                  Text(
                    'Sınıf bilgisayarınızı ekleyin, kilitleyin, yoklama alın ve ders programınızı yönetin.',
                    textAlign: TextAlign.center,
                    style: Theme.of(context).textTheme.bodyMedium,
                  ),
                  const SizedBox(height: 28),
                  if (!_manual) ...[
                    FilledButton.icon(
                      onPressed: _busy ? null : _openScanner,
                      icon: const Icon(Icons.qr_code_scanner),
                      label: const Padding(
                        padding: EdgeInsets.symmetric(vertical: 12),
                        child: Text('QR Kodu Tara'),
                      ),
                    ),
                    const SizedBox(height: 10),
                    OutlinedButton.icon(
                      onPressed: _busy ? null : () => setState(() => _manual = true),
                      icon: const Icon(Icons.keyboard),
                      label: const Text('Elle Kur'),
                    ),
                    const SizedBox(height: 16),
                    const Text(
                      'Bilgisayar ekranındaki OptimusLock kurulum sihirbazındaki '
                      'ya da öğretmen konsolundaki (web paneli) QR kodu tarayın.',
                      textAlign: TextAlign.center,
                      style: TextStyle(color: Color(0xFF64748B), fontSize: 13),
                    ),
                  ] else ...[
                    TextField(
                      controller: _nameCtrl,
                      decoration: const InputDecoration(
                        labelText: 'Bilgisayar adı',
                        hintText: 'Örn: BT-04',
                        border: OutlineInputBorder(),
                      ),
                    ),
                    const SizedBox(height: 12),
                    TextField(
                      controller: _kkCtrl,
                      textCapitalization: TextCapitalization.characters,
                      decoration: const InputDecoration(
                        labelText: 'Kurum kodu',
                        hintText: 'Örn: ATATURK-LISESI',
                        border: OutlineInputBorder(),
                      ),
                    ),
                    const SizedBox(height: 12),
                    TextField(
                      controller: _kaCtrl,
                      decoration: const InputDecoration(
                        labelText: 'Okul adı (isteğe bağlı)',
                        border: OutlineInputBorder(),
                      ),
                    ),
                    const SizedBox(height: 12),
                    Row(
                      children: [
                        Expanded(
                          child: DropdownButtonFormField<String>(
                            initialValue: _os,
                            decoration: const InputDecoration(
                              labelText: 'İşletim sistemi',
                              border: OutlineInputBorder(),
                            ),
                            items: const [
                              DropdownMenuItem(value: 'Windows', child: Text('Windows')),
                              DropdownMenuItem(value: 'Pardus', child: Text('Pardus')),
                              DropdownMenuItem(value: 'macOS', child: Text('macOS')),
                              DropdownMenuItem(value: 'Linux', child: Text('Linux')),
                            ],
                            onChanged: (v) => setState(() => _os = v ?? 'Windows'),
                          ),
                        ),
                        const SizedBox(width: 10),
                        Expanded(
                          child: DropdownButtonFormField<String>(
                            initialValue: _role,
                            decoration: const InputDecoration(
                              labelText: 'Rol',
                              border: OutlineInputBorder(),
                            ),
                            items: const [
                              DropdownMenuItem(value: 'student', child: Text('Öğrenci')),
                              DropdownMenuItem(value: 'teacher', child: Text('Öğretmen')),
                            ],
                            onChanged: (v) => setState(() => _role = v ?? 'student'),
                          ),
                        ),
                      ],
                    ),
                    const SizedBox(height: 16),
                    FilledButton(
                      onPressed: _busy ? null : _manualRegister,
                      child: Padding(
                        padding: const EdgeInsets.symmetric(vertical: 12),
                        child: _busy
                            ? const SizedBox(
                                width: 20,
                                height: 20,
                                child: CircularProgressIndicator(strokeWidth: 2),
                              )
                            : const Text('Cihazı Kaydet'),
                      ),
                    ),
                    const SizedBox(height: 10),
                    TextButton(
                      onPressed: _busy ? null : () => setState(() => _manual = false),
                      child: const Text('QR ile kuruluma dön'),
                    ),
                  ],
                  if (_busy) ...[
                    const SizedBox(height: 16),
                    const Center(child: CircularProgressIndicator()),
                  ],
                ],
              ),
            ),
          ),
        ),
      ),
    );
  }
}

/// Cihaz adı isteme ekranı (QR tarandıktan sonra).
class _NamePrompt extends StatefulWidget {
  const _NamePrompt({required this.suggested, required this.kk, required this.ka});

  final String suggested;
  final String kk;
  final String ka;

  @override
  State<_NamePrompt> createState() => _NamePromptState();
}

class _NamePromptState extends State<_NamePrompt> {
  late final TextEditingController _ctrl;

  @override
  void initState() {
    super.initState();
    _ctrl = TextEditingController(text: widget.suggested);
  }

  @override
  void dispose() {
    _ctrl.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(title: const Text('Cihaz Ekle')),
      body: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            Text(
              widget.ka.isNotEmpty ? widget.ka : widget.kk,
              style: Theme.of(context)
                  .textTheme
                  .titleMedium
                  ?.copyWith(fontWeight: FontWeight.bold),
            ),
            const SizedBox(height: 4),
            Text('Kurum kodu: ${widget.kk}',
                style: const TextStyle(color: Color(0xFF64748B))),
            const SizedBox(height: 20),
            TextField(
              controller: _ctrl,
              autofocus: true,
              maxLength: 64,
              decoration: const InputDecoration(
                labelText: 'Bilgisayar adı',
                hintText: 'Örn: BT-04, Lab-PC-12',
                border: OutlineInputBorder(),
                counterText: '',
              ),
            ),
            const SizedBox(height: 8),
            const Text(
              'Bu ad öğretmen izleme ekranında listelenir.',
              style: TextStyle(color: Color(0xFF64748B), fontSize: 13),
            ),
            const Spacer(),
            FilledButton(
              onPressed: () {
                final v = _ctrl.text.trim();
                if (v.isEmpty) return;
                Navigator.of(context).pop(v);
              },
              child: const Padding(
                padding: EdgeInsets.symmetric(vertical: 12),
                child: Text('Kaydet'),
              ),
            ),
          ],
        ),
      ),
    );
  }
}
