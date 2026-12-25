import 'dart:convert';
import 'dart:math';

import 'package:crypto/crypto.dart';
import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'sb.dart';

/// Öğrenci yönetim sayfası: kurumun öğrencilerini ve veli bilgilerini listeler,
/// ekler, düzenler ve siler. Tam ekran rota olarak açılır.
class OgrenciPage extends StatefulWidget {
  const OgrenciPage({super.key, required this.cfg});

  final AppCfg cfg;

  @override
  State<OgrenciPage> createState() => _OgrenciPageState();
}

class _OgrenciPageState extends State<OgrenciPage> {
  List<Student> _items = [];
  String? _error;
  bool _loading = true;

  @override
  void initState() {
    super.initState();
    _load();
  }

  void _snack(String text) {
    if (!mounted) return;
    ScaffoldMessenger.of(context)
      ..clearSnackBars()
      ..showSnackBar(SnackBar(content: Text(text)));
  }

  Future<void> _load() async {
    if (_items.isEmpty) setState(() => _loading = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final rows = await sb.get(
          'students?select=*&kurum_kodu=eq.${Uri.encodeComponent(widget.cfg.kk)}'
          '&order=ad.asc');
      if (!mounted) return;
      setState(() {
        _items = (rows as List)
            .map((e) => Student.fromJson(Map<String, dynamic>.from(e)))
            .toList();
        _error = null;
        _loading = false;
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _error = e.toString().replaceFirst('Exception: ', '');
        _loading = false;
      });
    }
  }

  /// Yeni öğrenci ekler ya da mevcut kaydı düzenler.
  Future<void> _edit([Student? s]) async {
    final res = await showDialog<Map<String, dynamic>>(
      context: context,
      builder: (_) => _StudentEditor(student: s),
    );
    if (res == null || !mounted) return;

    final ad = (res['ad'] ?? '').toString().trim();
    if (ad.isEmpty) {
      _snack('Öğrenci adı yazın.');
      return;
    }
    final pin = (res['pin'] ?? '').toString().trim();
    if (pin.isNotEmpty && (RegExp(r'^\d{4,6}$').hasMatch(pin) != true)) {
      _snack('PIN 4–6 haneli rakamlardan oluşmalıdır.');
      return;
    }

    final kod = (res['veli_kod'] ?? '').toString().trim();
    final body = <String, dynamic>{
      'ad': ad,
      'sinif': (res['sinif'] ?? '').toString().trim(),
      'veli_adi': (res['veli_adi'] ?? '').toString().trim(),
      'veli_tel': (res['veli_tel'] ?? '').toString().trim(),
      'veli_email': (res['veli_email'] ?? '').toString().trim(),
      // Boş kod null yazılır: veli_kod benzersiz (unique) olduğundan
      // birden fazla satır aynı boş değeri paylaşamaz.
      'veli_kod': kod.isEmpty ? null : kod,
      if (pin.isNotEmpty)
        'veli_pin_hash': sha256.convert(utf8.encode(pin)).toString(),
    };

    setState(() => _loading = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      if (s == null) {
        body['kurum_kodu'] = widget.cfg.kk;
        await sb.post('students', body);
      } else {
        await sb.patch(
            'students?id=eq.${Uri.encodeComponent(s.id)}', body);
      }
      if (!mounted) return;
      _snack(s == null ? '✓ $ad eklendi.' : '✓ $ad güncellendi.');
      await _load();
    } catch (e) {
      if (!mounted) return;
      setState(() => _loading = false);
      _snack(e.toString().replaceFirst('Exception: ', ''));
    }
  }

  Future<void> _confirmDelete(Student s) async {
    final ok = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Öğrenciyi sil'),
        content: Text(
            '"${s.ad}" ve veli bilgileri kurumunuzdan silinsin mı?\n\n'
            'Yoklama ve etkinlik kayıtları silinmez.'),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(ctx).pop(false),
            child: const Text('Vazgeç'),
          ),
          FilledButton(
            style:
                FilledButton.styleFrom(backgroundColor: const Color(0xFFDC2626)),
            onPressed: () => Navigator.of(ctx).pop(true),
            child: const Text('Sil'),
          ),
        ],
      ),
    );
    if (ok != true || !mounted) return;
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      await sb.del('students?id=eq.${Uri.encodeComponent(s.id)}');
      if (mounted) {
        ScaffoldMessenger.of(context)
          ..clearSnackBars()
          ..showSnackBar(SnackBar(content: Text('"${s.ad}" silindi.')));
        await _load();
      }
    } catch (e) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(content: Text(e.toString().replaceFirst('Exception: ', ''))),
        );
      }
    }
  }

  String _subtitle(Student s) {
    final parts = <String>[
      if (s.sinif.isNotEmpty) 'Sınıf: ${s.sinif}',
      if (s.veliAdi.isNotEmpty) 'Veli: ${s.veliAdi}',
      if (s.veliKod.isNotEmpty) 'Kod: ${s.veliKod}',
    ];
    return parts.join('  ·  ');
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text('Öğrenciler'),
        actions: [
          IconButton(
            tooltip: 'Öğrenci ekle',
            icon: const Icon(Icons.person_add),
            onPressed: () => _edit(),
          ),
        ],
      ),
      body: _loading && _items.isEmpty
          ? const Center(child: CircularProgressIndicator())
          : _error != null && _items.isEmpty
              ? ListView(
                  children: [
                    const SizedBox(height: 80),
                    Icon(Icons.cloud_off,
                        size: 56, color: Colors.grey.shade400),
                    const SizedBox(height: 12),
                    Text(_error!,
                        textAlign: TextAlign.center,
                        style: const TextStyle(color: Color(0xFF64748B))),
                    const SizedBox(height: 12),
                    Center(
                      child: OutlinedButton(
                        onPressed: _load,
                        child: const Text('Tekrar Dene'),
                      ),
                    ),
                  ],
                )
              : _items.isEmpty
                  ? ListView(
                      children: [
                        const SizedBox(height: 80),
                        Icon(Icons.people_outline,
                            size: 56, color: Colors.grey.shade400),
                        const SizedBox(height: 12),
                        const Text(
                          'Henüz öğrenci eklenmedi.\n'
                          'Sağ üstteki + düğmesiyle ilk öğrencinizi ekleyin.',
                          textAlign: TextAlign.center,
                          style: TextStyle(color: Color(0xFF64748B)),
                        ),
                      ],
                    )
                  : RefreshIndicator(
                      onRefresh: _load,
                      child: ListView.builder(
                        padding: const EdgeInsets.fromLTRB(12, 10, 12, 16),
                        itemCount: _items.length,
                        itemBuilder: (ctx, i) {
                          final s = _items[i];
                          return Card(
                            margin: const EdgeInsets.only(bottom: 8),
                            child: ListTile(
                              title: Text(
                                s.ad,
                                style: const TextStyle(
                                    fontWeight: FontWeight.w600),
                              ),
                              subtitle: _subtitle(s).isEmpty
                                  ? null
                                  : Text(
                                      _subtitle(s),
                                      style: const TextStyle(
                                          color: Color(0xFF64748B),
                                          fontSize: 12.5),
                                    ),
                              trailing: IconButton(
                                tooltip: 'Sil',
                                icon: const Icon(Icons.delete_outline,
                                    color: Color(0xFFDC2626)),
                                onPressed: () => _confirmDelete(s),
                              ),
                              onTap: () => _edit(s),
                            ),
                          );
                        },
                      ),
                    ),
    );
  }
}

/// Öğrenci ekleme/düzenleme penceresi. Kaydedildiğinde alanları Map olarak döner.
class _StudentEditor extends StatefulWidget {
  const _StudentEditor({this.student});

  final Student? student;

  @override
  State<_StudentEditor> createState() => _StudentEditorState();
}

class _StudentEditorState extends State<_StudentEditor> {
  late final TextEditingController _ad;
  late final TextEditingController _sinif;
  late final TextEditingController _veliAdi;
  late final TextEditingController _veliTel;
  late final TextEditingController _veliEmail;
  late final TextEditingController _veliKod;
  late final TextEditingController _pin;

  @override
  void initState() {
    super.initState();
    final s = widget.student;
    _ad = TextEditingController(text: s?.ad ?? '');
    _sinif = TextEditingController(text: s?.sinif ?? '');
    _veliAdi = TextEditingController(text: s?.veliAdi ?? '');
    _veliTel = TextEditingController(text: s?.veliTel ?? '');
    _veliEmail = TextEditingController(text: s?.veliEmail ?? '');
    _veliKod = TextEditingController(text: s?.veliKod ?? '');
    _pin = TextEditingController();
  }

  @override
  void dispose() {
    _ad.dispose();
    _sinif.dispose();
    _veliAdi.dispose();
    _veliTel.dispose();
    _veliEmail.dispose();
    _veliKod.dispose();
    _pin.dispose();
    super.dispose();
  }

  /// A–Z ve 0–9 karakterlerinden 8 haneli veli kodu üretir.
  String _kodUret() {
    const harfler = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789';
    final r = Random.secure();
    return List.generate(8, (_) => harfler[r.nextInt(harfler.length)]).join();
  }

  @override
  Widget build(BuildContext context) {
    final s = widget.student;
    return AlertDialog(
      title: Text(s == null ? 'Yeni Öğrenci' : 'Öğrenciyi Düzenle'),
      content: SizedBox(
        width: 380,
        child: SingleChildScrollView(
          child: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              TextField(
                controller: _ad,
                autofocus: true,
                textCapitalization: TextCapitalization.words,
                decoration: const InputDecoration(
                  labelText: 'Ad Soyad *',
                  border: OutlineInputBorder(),
                ),
              ),
              const SizedBox(height: 12),
              TextField(
                controller: _sinif,
                textCapitalization: TextCapitalization.characters,
                decoration: const InputDecoration(
                  labelText: 'Sınıf',
                  hintText: 'Örn: 4-A',
                  border: OutlineInputBorder(),
                ),
              ),
              const SizedBox(height: 12),
              TextField(
                controller: _veliAdi,
                textCapitalization: TextCapitalization.words,
                decoration: const InputDecoration(
                  labelText: 'Veli adı',
                  border: OutlineInputBorder(),
                ),
              ),
              const SizedBox(height: 12),
              TextField(
                controller: _veliTel,
                keyboardType: TextInputType.phone,
                decoration: const InputDecoration(
                  labelText: 'Veli telefon',
                  hintText: 'Örn: 0555 555 55 55',
                  border: OutlineInputBorder(),
                ),
              ),
              const SizedBox(height: 12),
              TextField(
                controller: _veliEmail,
                keyboardType: TextInputType.emailAddress,
                decoration: const InputDecoration(
                  labelText: 'Veli e-posta',
                  border: OutlineInputBorder(),
                ),
              ),
              const SizedBox(height: 12),
              Row(
                children: [
                  Expanded(
                    child: TextField(
                      controller: _veliKod,
                      textCapitalization: TextCapitalization.characters,
                      decoration: const InputDecoration(
                        labelText: 'Veli kodu',
                        hintText: '8 haneli',
                        border: OutlineInputBorder(),
                      ),
                    ),
                  ),
                  const SizedBox(width: 8),
                  FilledButton.tonal(
                    onPressed: () =>
                        setState(() => _veliKod.text = _kodUret()),
                    child: const Text('Kod Üret'),
                  ),
                ],
              ),
              const SizedBox(height: 12),
              TextField(
                controller: _pin,
                obscureText: true,
                maxLength: 6,
                keyboardType: TextInputType.number,
                decoration: const InputDecoration(
                  labelText: 'Veli PIN (isteğe bağlı)',
                  hintText: '4–6 hane',
                  border: OutlineInputBorder(),
                  counterText: '',
                ),
              ),
              if (s != null && s.veliPinHash.isNotEmpty) ...[
                const SizedBox(height: 6),
                const Text(
                  'PIN kayıtlı. Yeni bir PIN yazarsanız güncellenir; '
                  'boş bırakırsanız değişmez.',
                  style: TextStyle(color: Color(0xFF64748B), fontSize: 12),
                ),
              ],
            ],
          ),
        ),
      ),
      actions: [
        TextButton(
          onPressed: () => Navigator.of(context).pop(),
          child: const Text('Vazgeç'),
        ),
        FilledButton(
          onPressed: () => Navigator.of(context).pop({
            'ad': _ad.text,
            'sinif': _sinif.text,
            'veli_adi': _veliAdi.text,
            'veli_tel': _veliTel.text,
            'veli_email': _veliEmail.text,
            'veli_kod': _veliKod.text,
            'pin': _pin.text,
          }),
          child: const Text('Kaydet'),
        ),
      ],
    );
  }
}
