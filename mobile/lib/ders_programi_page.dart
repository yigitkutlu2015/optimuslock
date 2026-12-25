import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'sb.dart';

/// Haftalık ders programı sayfası: dersleri gün gün listeler, ekler, düzenler, siler.
class DersProgramiPage extends StatefulWidget {
  const DersProgramiPage({super.key, required this.cfg});

  final AppCfg cfg;

  @override
  State<DersProgramiPage> createState() => _DersProgramiPageState();
}

class _DersProgramiPageState extends State<DersProgramiPage> {
  static const _gunler = [
    'Pazartesi',
    'Salı',
    'Çarşamba',
    'Perşembe',
    'Cuma',
    'Cumartesi',
    'Pazar',
  ];

  List<DersSatiri> _items = [];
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
          'ders_programi?select=*&kurum_kodu=eq.${Uri.encodeComponent(widget.cfg.kk)}'
          '&order=gun,baslangic');
      if (!mounted) return;
      setState(() {
        _items = (rows as List)
            .map((e) => DersSatiri.fromJson(Map<String, dynamic>.from(e)))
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

  /// Ders ekler ya da mevcut kaydı düzenler.
  Future<void> _edit([DersSatiri? d]) async {
    final res = await showDialog<Map<String, dynamic>>(
      context: context,
      builder: (_) => _DersEditor(ders: d),
    );
    if (res == null || !mounted) return;

    final ad = (res['ders_adi'] ?? '').toString().trim();
    if (ad.isEmpty) {
      _snack('Ders adı yazın.');
      return;
    }
    final body = <String, dynamic>{
      'ders_adi': ad,
      'gun': res['gun'],
      'baslangic': res['baslangic'],
      'bitis': res['bitis'],
      'sinif': (res['sinif'] ?? '').toString().trim(),
      'ogretmen': (res['ogretmen'] ?? '').toString().trim(),
    };

    setState(() => _loading = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      if (d == null) {
        body['kurum_kodu'] = widget.cfg.kk;
        body['sira'] = 0;
        await sb.post('ders_programi', body);
      } else {
        await sb.patch(
            'ders_programi?id=eq.${Uri.encodeComponent(d.id)}', body);
      }
      if (!mounted) return;
      _snack(d == null ? '✓ $ad eklendi.' : '✓ $ad güncellendi.');
      await _load();
    } catch (e) {
      if (!mounted) return;
      setState(() => _loading = false);
      _snack(e.toString().replaceFirst('Exception: ', ''));
    }
  }

  Future<void> _confirmDelete(DersSatiri d) async {
    final ok = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Dersi sil'),
        content: Text('"${d.dersAdi}" dersi programdan silinsin mı?'),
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
      await sb.del('ders_programi?id=eq.${Uri.encodeComponent(d.id)}');
      if (mounted) {
        ScaffoldMessenger.of(context)
          ..clearSnackBars()
          ..showSnackBar(
              SnackBar(content: Text('"${d.dersAdi}" silindi.')));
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

  /// 'HH:MM:SS' ya da 'HH:MM' biçimini 'HH:MM' olarak gösterir.
  static String _saatKisa(String s) => s.length >= 5 ? s.substring(0, 5) : s;

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(title: const Text('Ders Programı')),
      floatingActionButton: FloatingActionButton.extended(
        onPressed: () => _edit(),
        icon: const Icon(Icons.add),
        label: const Text('Ders Ekle'),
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
                        Icon(Icons.calendar_month_outlined,
                            size: 56, color: Colors.grey.shade400),
                        const SizedBox(height: 12),
                        const Text(
                          'Ders programı boş.\n'
                          'Aşağıdaki düğmeyle ilk dersinizi ekleyin.',
                          textAlign: TextAlign.center,
                          style: TextStyle(color: Color(0xFF64748B)),
                        ),
                      ],
                    )
                  : RefreshIndicator(
                      onRefresh: _load,
                      child: ListView(
                        padding: const EdgeInsets.fromLTRB(12, 4, 12, 88),
                        children: _buildGroups(),
                      ),
                    ),
    );
  }

  /// Satırları gün başlıklarıyla birlikte gruplar (hafta sonu yalnızca
  /// kayıt varsa gösterilir).
  List<Widget> _buildGroups() {
    final groups = <int, List<DersSatiri>>{};
    for (final d in _items) {
      groups.putIfAbsent(d.gun, () => []).add(d);
    }
    final out = <Widget>[];
    for (var gun = 1; gun <= 7; gun++) {
      final list = groups[gun];
      if (list == null || list.isEmpty) continue;
      out.add(Padding(
        padding: const EdgeInsets.fromLTRB(4, 12, 4, 6),
        child: Text(
          _gunler[gun - 1],
          style: const TextStyle(
            fontWeight: FontWeight.bold,
            fontSize: 15,
            color: Color(0xFF0F172A),
          ),
        ),
      ));
      out.addAll(list.map(_row));
    }
    return out;
  }

  Widget _row(DersSatiri d) {
    final saat = '${_saatKisa(d.baslangic)} – ${_saatKisa(d.bitis)}';
    final alt = <String>[
      saat,
      if (d.sinif.isNotEmpty) d.sinif,
      if (d.ogretmen.isNotEmpty) d.ogretmen,
    ];
    return Card(
      margin: const EdgeInsets.only(bottom: 8),
      child: ListTile(
        leading: const CircleAvatar(
          backgroundColor: Color(0xFFDBEAFE),
          child: Icon(Icons.menu_book, size: 20, color: Color(0xFF2563EB)),
        ),
        title: Text(
          d.dersAdi,
          style: const TextStyle(fontWeight: FontWeight.w600),
        ),
        subtitle: Text(
          alt.join('  ·  '),
          style: const TextStyle(color: Color(0xFF64748B), fontSize: 12.5),
        ),
        trailing: IconButton(
          tooltip: 'Sil',
          icon: const Icon(Icons.delete_outline, color: Color(0xFFDC2626)),
          onPressed: () => _confirmDelete(d),
        ),
        onTap: () => _edit(d),
      ),
    );
  }
}

/// Ders ekleme/düzenleme penceresi. Kaydedildiğinde alanları Map olarak döner.
class _DersEditor extends StatefulWidget {
  const _DersEditor({this.ders});

  final DersSatiri? ders;

  @override
  State<_DersEditor> createState() => _DersEditorState();
}

class _DersEditorState extends State<_DersEditor> {
  static const _gunler = [
    'Pazartesi',
    'Salı',
    'Çarşamba',
    'Perşembe',
    'Cuma',
    'Cumartesi',
    'Pazar',
  ];

  late final TextEditingController _dersAdi;
  late final TextEditingController _sinif;
  late final TextEditingController _ogretmen;
  late int _gun;
  late TimeOfDay _baslangic;
  late TimeOfDay _bitis;

  @override
  void initState() {
    super.initState();
    final d = widget.ders;
    _dersAdi = TextEditingController(text: d?.dersAdi ?? '');
    _sinif = TextEditingController(text: d?.sinif ?? '');
    _ogretmen = TextEditingController(text: d?.ogretmen ?? '');
    _gun = d?.gun ?? DateTime.now().weekday;
    _baslangic = _saatParse(d?.baslangic ?? '08:30:00');
    _bitis = _saatParse(d?.bitis ?? '09:20:00');
  }

  @override
  void dispose() {
    _dersAdi.dispose();
    _sinif.dispose();
    _ogretmen.dispose();
    super.dispose();
  }

  static TimeOfDay _saatParse(String s) {
    final p = s.split(':');
    return TimeOfDay(
      hour: int.tryParse(p.isNotEmpty ? p[0] : '') ?? 8,
      minute: p.length > 1 ? (int.tryParse(p[1]) ?? 0) : 0,
    );
  }

  static String _saatYaz(TimeOfDay t) =>
      '${t.hour.toString().padLeft(2, '0')}:'
      '${t.minute.toString().padLeft(2, '0')}:00';

  Future<void> _secSaat(bool baslangic) async {
    final secilen = await showTimePicker(
      context: context,
      initialTime: baslangic ? _baslangic : _bitis,
    );
    if (secilen == null || !mounted) return;
    setState(() {
      if (baslangic) {
        _baslangic = secilen;
      } else {
        _bitis = secilen;
      }
    });
  }

  @override
  Widget build(BuildContext context) {
    final d = widget.ders;
    return AlertDialog(
      title: Text(d == null ? 'Yeni Ders' : 'Dersi Düzenle'),
      content: SizedBox(
        width: 380,
        child: SingleChildScrollView(
          child: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: [
              TextField(
                controller: _dersAdi,
                autofocus: true,
                textCapitalization: TextCapitalization.words,
                decoration: const InputDecoration(
                  labelText: 'Ders adı *',
                  hintText: 'Örn: Matematik',
                  border: OutlineInputBorder(),
                ),
              ),
              const SizedBox(height: 12),
              DropdownButtonFormField<int>(
                initialValue: _gun,
                decoration: const InputDecoration(
                  labelText: 'Gün',
                  border: OutlineInputBorder(),
                ),
                items: [
                  for (var i = 0; i < _gunler.length; i++)
                    DropdownMenuItem(value: i + 1, child: Text(_gunler[i])),
                ],
                onChanged: (v) => setState(() => _gun = v ?? 1),
              ),
              const SizedBox(height: 12),
              Row(
                children: [
                  Expanded(
                    child: OutlinedButton.icon(
                      onPressed: () => _secSaat(true),
                      icon: const Icon(Icons.schedule, size: 16),
                      label: Text('Başlangıç: ${_saatKisa(_baslangic)}'),
                    ),
                  ),
                  const SizedBox(width: 8),
                  Expanded(
                    child: OutlinedButton.icon(
                      onPressed: () => _secSaat(false),
                      icon: const Icon(Icons.schedule, size: 16),
                      label: Text('Bitiş: ${_saatKisa(_bitis)}'),
                    ),
                  ),
                ],
              ),
              const SizedBox(height: 12),
              TextField(
                controller: _sinif,
                textCapitalization: TextCapitalization.characters,
                decoration: const InputDecoration(
                  labelText: 'Sınıf (isteğe bağlı)',
                  hintText: 'Örn: 4-A',
                  border: OutlineInputBorder(),
                ),
              ),
              const SizedBox(height: 12),
              TextField(
                controller: _ogretmen,
                textCapitalization: TextCapitalization.words,
                decoration: const InputDecoration(
                  labelText: 'Öğretmen (isteğe bağlı)',
                  border: OutlineInputBorder(),
                ),
              ),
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
            'ders_adi': _dersAdi.text,
            'gun': _gun,
            'baslangic': _saatYaz(_baslangic),
            'bitis': _saatYaz(_bitis),
            'sinif': _sinif.text,
            'ogretmen': _ogretmen.text,
          }),
          child: const Text('Kaydet'),
        ),
      ],
    );
  }

  static String _saatKisa(TimeOfDay t) =>
      '${t.hour.toString().padLeft(2, '0')}:${t.minute.toString().padLeft(2, '0')}';
}
