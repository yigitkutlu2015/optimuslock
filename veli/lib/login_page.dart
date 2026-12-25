import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'sb.dart';

/// Veli girişi: öğretmenin verdiği 8 haneli veli kodu (gerekirse PIN) ile
/// öğrenci kaydını bulur ve oturumu kaydeder.
class LoginPage extends StatefulWidget {
  const LoginPage({super.key, required this.cfg, required this.onDone});

  final AppCfg cfg;
  final ValueChanged<AppCfg> onDone;

  @override
  State<LoginPage> createState() => _LoginPageState();
}

class _LoginPageState extends State<LoginPage> {
  final _kodCtrl = TextEditingController();
  final _pinCtrl = TextEditingController();
  final _urlCtrl = TextEditingController();
  final _keyCtrl = TextEditingController();
  final _pinFocus = FocusNode();
  bool _pinShown = false; // veli_pin_hash doluysa true olur
  bool _busy = false;
  String? _error;
  String? _hint;

  @override
  void initState() {
    super.initState();
    _urlCtrl.text = widget.cfg.url;
    _keyCtrl.text = widget.cfg.key;
  }

  @override
  void dispose() {
    _kodCtrl.dispose();
    _pinCtrl.dispose();
    _urlCtrl.dispose();
    _keyCtrl.dispose();
    _pinFocus.dispose();
    super.dispose();
  }

  void _fail(String text) {
    if (!mounted) return;
    setState(() {
      _error = text;
      _busy = false;
    });
  }

  /// Veli kodunu arar; kod büyük/küçük harf duyarlı olabileceği için
  /// bulunamazsa büyük harfli biçimiyle bir kez daha dener.
  Future<Ogrenci?> _lookup(String code) async {
    final sb = Sb(widget.cfg.url.trim(), widget.cfg.key.trim());
    Future<Ogrenci?> tryWith(String c) async {
      final rows = await sb.get(
          'students?veli_kod=eq.${Uri.encodeComponent(c)}&select=*');
      final list = rows as List;
      if (list.isEmpty) return null;
      return Ogrenci.fromJson(Map<String, dynamic>.from(list.first));
    }

    final o = await tryWith(code);
    if (o != null) return o;
    final up = code.toUpperCase();
    if (up == code) return null;
    return tryWith(up);
  }

  Future<void> _submit() async {
    if (_busy) return;
    final code = _kodCtrl.text.trim();
    if (code.isEmpty) {
      setState(() => _error = 'Veli kodunu yazın.');
      return;
    }
    // Gelişmiş alan elle doldurulduysa önce onu uygula
    final url = _urlCtrl.text.trim();
    final key = _keyCtrl.text.trim();
    if (url.isNotEmpty) widget.cfg.url = url;
    if (key.isNotEmpty) widget.cfg.key = key;
    await widget.cfg.save();

    setState(() {
      _busy = true;
      _error = null;
      _hint = null;
    });
    try {
      final o = await _lookup(code);
      if (o == null) {
        _fail('Veli kodu bulunamadı.');
        return;
      }
      if (o.id.isEmpty) {
        _fail('Veli kodu bulunamadı.');
        return;
      }

      // PIN zorunluysa ve henüz gösterilmediyse alanı aç
      if (o.veliPinHash.isNotEmpty && !_pinShown) {
        if (!mounted) return;
        setState(() {
          _pinShown = true;
          _busy = false;
          _hint = 'Bu kayıt için öğretmeniniz PIN tanımlamış — girin.';
        });
        _pinFocus.requestFocus();
        return;
      }

      // PIN doğrulama (SHA-256 karşılaştırması)
      if (o.veliPinHash.isNotEmpty) {
        final pin = _pinCtrl.text.trim();
        if (pin.isEmpty) {
          _fail('PIN girin.');
          return;
        }
        if (sha256Hex(pin) != o.veliPinHash.toLowerCase()) {
          _fail('PIN hatalı.');
          return;
        }
      }

      // Başarılı: öğrenci bilgilerini kaydet ve ana ekrana geç
      widget.cfg
        ..studentId = o.id
        ..kk = o.kurumKodu
        ..ad = o.ad;
      await widget.cfg.save();
      if (!mounted) return;
      _snack('✓ Giriş yapıldı — ${o.ad}');
      widget.onDone(widget.cfg);
    } catch (e) {
      _fail(e.toString().replaceFirst('Exception: ', ''));
    } finally {
      if (mounted) setState(() => _busy = false);
    }
  }

  void _snack(String text) {
    if (!mounted) return;
    ScaffoldMessenger.of(context)
      ..clearSnackBars()
      ..showSnackBar(SnackBar(content: Text(text)));
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      body: SafeArea(
        child: Center(
          child: SingleChildScrollView(
            padding: const EdgeInsets.all(24),
            child: ConstrainedBox(
              constraints: const BoxConstraints(maxWidth: 420),
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.stretch,
                children: [
                  const Icon(Icons.family_restroom, size: 64, color: Color(0xFF2563EB)),
                  const SizedBox(height: 12),
                  Text(
                    'OptimusLock Veli',
                    textAlign: TextAlign.center,
                    style: Theme.of(context)
                        .textTheme
                        .headlineSmall
                        ?.copyWith(fontWeight: FontWeight.bold),
                  ),
                  const SizedBox(height: 6),
                  const Text(
                    'Öğretmeninizin verdiği veli kodunu yazarak çocuğunuzun\n'
                    'yoklama ve etkinliklerini takip edin.',
                    textAlign: TextAlign.center,
                    style: TextStyle(color: Color(0xFF64748B), fontSize: 13),
                  ),
                  const SizedBox(height: 28),
                  TextField(
                    controller: _kodCtrl,
                    autofocus: true,
                    textCapitalization: TextCapitalization.characters,
                    keyboardType: TextInputType.text,
                    textInputAction:
                        _pinShown ? TextInputAction.next : TextInputAction.done,
                    autofillHints: const [AutofillHints.oneTimeCode],
                    decoration: const InputDecoration(
                      labelText: 'Veli Kodu',
                      hintText: '8 haneli kod',
                      prefixIcon: Icon(Icons.pin_outlined),
                      border: OutlineInputBorder(),
                    ),
                    onSubmitted: (_) =>
                        _pinShown ? _pinFocus.requestFocus() : _submit(),
                  ),
                  if (_pinShown) ...[
                    const SizedBox(height: 14),
                    TextField(
                      controller: _pinCtrl,
                      focusNode: _pinFocus,
                      autofocus: true,
                      obscureText: true,
                      keyboardType: TextInputType.number,
                      textInputAction: TextInputAction.done,
                      decoration: const InputDecoration(
                        labelText: 'PIN',
                        prefixIcon: Icon(Icons.lock_outline),
                        border: OutlineInputBorder(),
                      ),
                      onSubmitted: (_) => _submit(),
                    ),
                  ],
                  if (_error != null) ...[
                    const SizedBox(height: 12),
                    Text(
                      _error!,
                      style: const TextStyle(
                          color: Color(0xFFDC2626), fontSize: 13),
                    ),
                  ],
                  if (_hint != null) ...[
                    const SizedBox(height: 12),
                    Text(
                      _hint!,
                      style: const TextStyle(
                          color: Color(0xFF2563EB), fontSize: 13),
                    ),
                  ],
                  const SizedBox(height: 20),
                  FilledButton(
                    onPressed: _busy ? null : _submit,
                    child: Padding(
                      padding: const EdgeInsets.symmetric(vertical: 12),
                      child: _busy
                          ? const SizedBox(
                              width: 20,
                              height: 20,
                              child:
                                  CircularProgressIndicator(strokeWidth: 2),
                            )
                          : const Text('Giriş'),
                    ),
                  ),
                  const SizedBox(height: 8),
                  // Bağlantı bilgisi normalde gömülüdür; gerektiğinde
                  // "Gelişmiş" bölümünden değiştirilebilir.
                  ExpansionTile(
                    tilePadding: EdgeInsets.zero,
                    title: const Text(
                      'Gelişmiş',
                      style:
                          TextStyle(fontSize: 13, color: Color(0xFF64748B)),
                    ),
                    children: [
                      TextField(
                        controller: _urlCtrl,
                        keyboardType: TextInputType.url,
                        decoration: const InputDecoration(
                          labelText: 'Supabase adresi',
                          border: OutlineInputBorder(),
                        ),
                      ),
                      const SizedBox(height: 12),
                      TextField(
                        controller: _keyCtrl,
                        decoration: const InputDecoration(
                          labelText: 'API anahtarı',
                          border: OutlineInputBorder(),
                        ),
                      ),
                    ],
                  ),
                  const SizedBox(height: 8),
                  const Text(
                    'Kodunuzu çocuğunuzun sınıf öğretmeninden alabilirsiniz.',
                    textAlign: TextAlign.center,
                    style: TextStyle(color: Color(0xFF94A3B8), fontSize: 12),
                  ),
                ],
              ),
            ),
          ),
        ),
      ),
    );
  }
}
