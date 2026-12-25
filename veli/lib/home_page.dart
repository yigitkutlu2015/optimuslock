import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'sb.dart';

/// Ana ekran: Bildirimler / Yoklama / Ders Programı sekmeleri, üstte
/// öğrencinin adı ve çıkış eylemi.
class HomePage extends StatefulWidget {
  const HomePage({super.key, required this.cfg, required this.onLogout});

  final AppCfg cfg;
  final VoidCallback onLogout;

  @override
  State<HomePage> createState() => _HomePageState();
}

class _HomePageState extends State<HomePage> {
  int _index = 0;
  List<Bildirim> _bildirimler = [];
  bool _loading = true;
  String? _error;

  @override
  void initState() {
    super.initState();
    _load();
  }

  int get _okunmayan => _bildirimler.where((b) => !b.okundu).length;

  Future<void> _load() async {
    if (_bildirimler.isEmpty) setState(() => _loading = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final rows = await sb.get(
          'veli_bildirim?student_id=eq.${Uri.encodeComponent(widget.cfg.studentId)}'
          '&select=*&order=created_at.desc&limit=100');
      if (!mounted) return;
      setState(() {
        _bildirimler = (rows as List)
            .map((e) => Bildirim.fromJson(Map<String, dynamic>.from(e)))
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

  /// Bildirime dokununca sunucuda okundu olarak işaretler.
  Future<void> _okunduYap(Bildirim b) async {
    if (b.okundu) return;
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      await sb.patch(
          'veli_bildirim?id=eq.${Uri.encodeComponent(b.id)}', {'okundu': true});
      if (!mounted) return;
      setState(() => b.okundu = true);
    } catch (e) {
      if (!mounted) return;
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text(e.toString().replaceFirst('Exception: ', ''))),
      );
    }
  }

  Future<void> _cikis() async {
    final ok = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Çıkış'),
        content: const Text('Oturum kapatılsın mı?'),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(ctx).pop(false),
            child: const Text('Vazgeç'),
          ),
          FilledButton(
            style:
                FilledButton.styleFrom(backgroundColor: const Color(0xFFDC2626)),
            onPressed: () => Navigator.of(ctx).pop(true),
            child: const Text('Çıkış Yap'),
          ),
        ],
      ),
    );
    if (ok == true) widget.onLogout();
  }

  /// Sekme simgesi; okunmamış bildirim varsa üstünde sayı rozeti taşır.
  Widget _icon(IconData data, int count) {
    if (count <= 0) return Icon(data);
    return Stack(
      clipBehavior: Clip.none,
      children: [
        Icon(data),
        Positioned(
          right: -2,
          top: -2,
          child: Container(
            padding: const EdgeInsets.symmetric(horizontal: 4, vertical: 1),
            decoration: BoxDecoration(
              color: const Color(0xFFDC2626),
              borderRadius: BorderRadius.circular(10),
              border: Border.all(color: Colors.white, width: 1.5),
            ),
            child: Text(
              count > 99 ? '99+' : '$count',
              style: const TextStyle(
                  color: Colors.white,
                  fontSize: 9,
                  fontWeight: FontWeight.bold),
            ),
          ),
        ),
      ],
    );
  }

  @override
  Widget build(BuildContext context) {
    final pages = [
      BildirimlerTab(
        items: _bildirimler,
        loading: _loading,
        error: _error,
        onRefresh: _load,
        onTap: _okunduYap,
      ),
      YoklamaTab(cfg: widget.cfg),
      ProgramTab(cfg: widget.cfg),
    ];
    return Scaffold(
      appBar: AppBar(
        title: Row(
          children: [
            const Icon(Icons.school, size: 22),
            const SizedBox(width: 8),
            Expanded(
              child: Text(
                widget.cfg.ad.isEmpty
                    ? 'OptimusLock Veli'
                    : 'Merhaba, ${widget.cfg.ad}',
                overflow: TextOverflow.ellipsis,
              ),
            ),
          ],
        ),
        actions: [
          IconButton(
            tooltip: 'Çıkış',
            icon: const Icon(Icons.logout),
            onPressed: _cikis,
          ),
        ],
      ),
      body: IndexedStack(index: _index, children: pages),
      bottomNavigationBar: NavigationBar(
        selectedIndex: _index,
        onDestinationSelected: (i) => setState(() => _index = i),
        destinations: [
          NavigationDestination(
            icon: _icon(Icons.notifications_outlined, _okunmayan),
            selectedIcon: _icon(Icons.notifications, _okunmayan),
            label: 'Bildirimler',
          ),
          const NavigationDestination(
            icon: Icon(Icons.fact_check_outlined),
            selectedIcon: Icon(Icons.fact_check),
            label: 'Yoklama',
          ),
          const NavigationDestination(
            icon: Icon(Icons.calendar_month_outlined),
            selectedIcon: Icon(Icons.calendar_month),
            label: 'Ders Programı',
          ),
        ],
      ),
    );
  }
}

/// Boş / hata durumlarını gösteren ortalanmış blok.
class _BosDurum extends StatelessWidget {
  const _BosDurum({required this.icon, required this.text, this.retry});

  final IconData icon;
  final String text;
  final VoidCallback? retry;

  @override
  Widget build(BuildContext context) {
    return ListView(
      children: [
        const SizedBox(height: 80),
        Icon(icon, size: 56, color: Colors.grey.shade400),
        const SizedBox(height: 12),
        Text(text,
            textAlign: TextAlign.center,
            style: const TextStyle(color: Color(0xFF64748B))),
        if (retry != null) ...[
          const SizedBox(height: 12),
          Center(
            child: OutlinedButton(
                onPressed: retry, child: const Text('Tekrar Dene')),
          ),
        ],
      ],
    );
  }
}

// ================================================================ Bildirimler

/// veli_bildirim listesi; karta dokununca okundu işaretler.
class BildirimlerTab extends StatelessWidget {
  const BildirimlerTab({
    super.key,
    required this.items,
    required this.loading,
    required this.error,
    required this.onRefresh,
    required this.onTap,
  });

  final List<Bildirim> items;
  final bool loading;
  final String? error;
  final Future<void> Function() onRefresh;
  final ValueChanged<Bildirim> onTap;

  IconData _tipIcon(String tip) {
    switch (tip) {
      case 'yoklama':
        return Icons.how_to_reg;
      case 'etkinlik':
        return Icons.emoji_events;
      default:
        return Icons.campaign;
    }
  }

  Color _tipRenk(String tip) {
    switch (tip) {
      case 'yoklama':
        return const Color(0xFF2563EB);
      case 'etkinlik':
        return const Color(0xFFF59E0B);
      default:
        return const Color(0xFF16A34A);
    }
  }

  @override
  Widget build(BuildContext context) {
    if (loading && items.isEmpty) {
      return const Center(child: CircularProgressIndicator());
    }
    if (error != null && items.isEmpty) {
      return _BosDurum(icon: Icons.cloud_off, text: error!, retry: onRefresh);
    }
    if (items.isEmpty) {
      return _BosDurum(
          icon: Icons.notifications_none,
          text: 'Henüz bildiriminiz yok.',
          retry: onRefresh);
    }
    return RefreshIndicator(
      onRefresh: onRefresh,
      child: ListView.builder(
        padding: const EdgeInsets.fromLTRB(12, 12, 12, 12),
        itemCount: items.length,
        itemBuilder: (ctx, i) {
          final b = items[i];
          return Card(
            margin: const EdgeInsets.only(bottom: 10),
            shape: RoundedRectangleBorder(
              borderRadius: BorderRadius.circular(14),
              side: b.okundu
                  ? BorderSide.none
                  : const BorderSide(color: Color(0xFF2563EB), width: 1.5),
            ),
            color: b.okundu ? null : const Color(0xFFEFF6FF),
            child: ListTile(
              onTap: () => onTap(b),
              leading: CircleAvatar(
                backgroundColor: _tipRenk(b.tip).withValues(alpha: 0.12),
                child: Icon(_tipIcon(b.tip), color: _tipRenk(b.tip)),
              ),
              title: Text(
                b.baslik,
                style: TextStyle(
                  fontWeight: b.okundu ? FontWeight.normal : FontWeight.bold,
                ),
              ),
              subtitle: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: [
                  if (b.icerik.isNotEmpty)
                    Padding(
                      padding: const EdgeInsets.only(top: 4),
                      child: Text(b.icerik),
                    ),
                  Padding(
                    padding: const EdgeInsets.only(top: 6),
                    child: Text(
                      golgeZaman(b.createdAt),
                      style: const TextStyle(
                          fontSize: 11, color: Color(0xFF94A3B8)),
                    ),
                  ),
                ],
              ),
              trailing: b.okundu
                  ? null
                  : const Icon(Icons.circle,
                      size: 10, color: Color(0xFF2563EB)),
            ),
          );
        },
      ),
    );
  }
}

// ==================================================================== Yoklama

/// Son 30 günün yoklama kayıtları + gün bazında etkinlik puanları.
class YoklamaTab extends StatefulWidget {
  const YoklamaTab({super.key, required this.cfg});

  final AppCfg cfg;

  @override
  State<YoklamaTab> createState() => _YoklamaTabState();
}

class _YoklamaTabState extends State<YoklamaTab> {
  List<YoklamaKayit> _yoklamalar = [];
  List<EtkinlikKayit> _etkinlikler = [];
  bool _loading = true;
  String? _error;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    if (_yoklamalar.isEmpty) setState(() => _loading = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final sid = Uri.encodeComponent(widget.cfg.studentId);
      final res = await Future.wait([
        sb.get(
            'yoklama?student_id=eq.$sid&select=*&order=tarih.desc&limit=30'),
        sb.get(
            'etkinlik?student_id=eq.$sid&select=*&order=tarih.desc&limit=30'),
      ]);
      if (!mounted) return;
      setState(() {
        _yoklamalar = (res[0] as List)
            .map((e) => YoklamaKayit.fromJson(Map<String, dynamic>.from(e)))
            .toList();
        _etkinlikler = (res[1] as List)
            .map((e) => EtkinlikKayit.fromJson(Map<String, dynamic>.from(e)))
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

  /// Gün → o günün yoklama kaydı (aynı günde birden fazla kayıt varsa
  /// listedeki ilk, yani en yeni olan kullanılır).
  Map<String, YoklamaKayit> _gunYoklama() {
    final map = <String, YoklamaKayit>{};
    for (final y in _yoklamalar) {
      map.putIfAbsent(tarihKisa(y.tarih), () => y);
    }
    return map;
  }

  /// Gün → o günün etkinlikleri.
  Map<String, List<EtkinlikKayit>> _gunEtkinlik() {
    final map = <String, List<EtkinlikKayit>>{};
    for (final e in _etkinlikler) {
      map.putIfAbsent(tarihKisa(e.tarih), () => []).add(e);
    }
    return map;
  }

  Color _durumRenk(String durum) {
    switch (durum) {
      case 'var':
        return const Color(0xFF16A34A);
      case 'yok':
        return const Color(0xFFDC2626);
      case 'gec':
        return const Color(0xFFF59E0B);
      case 'izinli':
        return const Color(0xFF2563EB);
      default:
        return const Color(0xFF64748B);
    }
  }

  @override
  Widget build(BuildContext context) {
    if (_loading && _yoklamalar.isEmpty) {
      return const Center(child: CircularProgressIndicator());
    }
    if (_error != null && _yoklamalar.isEmpty) {
      return _BosDurum(icon: Icons.cloud_off, text: _error!, retry: _load);
    }
    if (_yoklamalar.isEmpty) {
      return _BosDurum(
          icon: Icons.fact_check_outlined,
          text: 'Son 30 günde yoklama kaydı bulunamadı.',
          retry: _load);
    }

    final gunler = _gunYoklama();
    final etkinlikler = _gunEtkinlik();
    final yokGun = gunler.values.where((y) => y.durum == 'yok').length;
    final gecGun = gunler.values.where((y) => y.durum == 'gec').length;
    final keys = gunler.keys.toList(); // zaten tarih.desc sıralı

    return RefreshIndicator(
      onRefresh: _load,
      child: ListView(
        padding: const EdgeInsets.fromLTRB(12, 12, 12, 12),
        children: [
          // Özet başlığı
          Container(
            padding: const EdgeInsets.all(14),
            decoration: BoxDecoration(
              color: const Color(0xFF0F172A),
              borderRadius: BorderRadius.circular(14),
            ),
            child: Row(
              children: [
                const Icon(Icons.summarize, color: Colors.white, size: 22),
                const SizedBox(width: 10),
                Expanded(
                  child: Text(
                    'Bu dönem: $yokGun gün yok / $gecGun gün geç',
                    style: const TextStyle(
                        color: Colors.white,
                        fontSize: 14,
                        fontWeight: FontWeight.bold),
                  ),
                ),
              ],
            ),
          ),
          const SizedBox(height: 12),
          for (final key in keys)
            Builder(builder: (ctx) {
              final y = gunler[key]!;
              final gunEtkinlik = etkinlikler[key] ?? const [];
              final puan = gunEtkinlik.fold<int>(0, (a, b) => a + b.puan);
              return Card(
                margin: const EdgeInsets.only(bottom: 10),
                shape: RoundedRectangleBorder(
                    borderRadius: BorderRadius.circular(14)),
                child: Padding(
                  padding: const EdgeInsets.all(12),
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Row(
                        children: [
                          Expanded(
                            child: Text(
                              tarihAdi(y.tarih),
                              style: const TextStyle(
                                  fontWeight: FontWeight.bold, fontSize: 14),
                            ),
                          ),
                          Container(
                            padding: const EdgeInsets.symmetric(
                                horizontal: 10, vertical: 4),
                            decoration: BoxDecoration(
                              color: _durumRenk(y.durum).withValues(alpha: 0.14),
                              borderRadius: BorderRadius.circular(20),
                            ),
                            child: Text(
                              durumEtiketi(y.durum),
                              style: TextStyle(
                                color: _durumRenk(y.durum),
                                fontWeight: FontWeight.bold,
                                fontSize: 12,
                              ),
                            ),
                          ),
                        ],
                      ),
                      if (y.notlar.isNotEmpty) ...[
                        const SizedBox(height: 8),
                        Text(
                          y.notlar,
                          style: const TextStyle(
                              fontSize: 13, color: Color(0xFF475569)),
                        ),
                      ],
                      if (gunEtkinlik.isNotEmpty) ...[
                        const SizedBox(height: 8),
                        Row(
                          children: [
                            const Icon(Icons.emoji_events,
                                size: 16, color: Color(0xFFF59E0B)),
                            const SizedBox(width: 6),
                            Text(
                              'Etkinlik: $puan/${gunEtkinlik.length * 5}',
                              style: const TextStyle(
                                  fontSize: 13,
                                  fontWeight: FontWeight.w600,
                                  color: Color(0xFFB45309)),
                            ),
                          ],
                        ),
                      ],
                    ],
                  ),
                ),
              );
            }),
        ],
      ),
    );
  }
}

// =============================================================== Ders Programı

/// kurum koduna göre ders programı, günlere gruplanmış.
class ProgramTab extends StatefulWidget {
  const ProgramTab({super.key, required this.cfg});

  final AppCfg cfg;

  @override
  State<ProgramTab> createState() => _ProgramTabState();
}

class _ProgramTabState extends State<ProgramTab> {
  List<DersKayit> _dersler = [];
  bool _loading = true;
  String? _error;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    if (_dersler.isEmpty) setState(() => _loading = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final rows = await sb.get(
          'ders_programi?kurum_kodu=eq.${Uri.encodeComponent(widget.cfg.kk)}'
          '&select=*&order=gun,baslangic');
      if (!mounted) return;
      setState(() {
        _dersler = (rows as List)
            .map((e) => DersKayit.fromJson(Map<String, dynamic>.from(e)))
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

  @override
  Widget build(BuildContext context) {
    if (_loading && _dersler.isEmpty) {
      return const Center(child: CircularProgressIndicator());
    }
    if (_error != null && _dersler.isEmpty) {
      return _BosDurum(icon: Icons.cloud_off, text: _error!, retry: _load);
    }
    if (_dersler.isEmpty) {
      return _BosDurum(
          icon: Icons.calendar_month_outlined,
          text: 'Ders programı bulunamadı.',
          retry: _load);
    }

    // Günlere grupla (1=Pazartesi … 7=Pazar)
    final gruplar = <int, List<DersKayit>>{};
    for (final d in _dersler) {
      gruplar.putIfAbsent(d.gun, () => []).add(d);
    }
    final gunler = gruplar.keys.toList()..sort();

    return RefreshIndicator(
      onRefresh: _load,
      child: ListView(
        padding: const EdgeInsets.fromLTRB(12, 12, 12, 12),
        children: [
          for (final gun in gunler) ...[
            Padding(
              padding: const EdgeInsets.fromLTRB(4, 6, 4, 8),
              child: Text(
                gunAdi(gun),
                style: const TextStyle(
                    fontSize: 15,
                    fontWeight: FontWeight.bold,
                    color: Color(0xFF0F172A)),
              ),
            ),
            for (final d in gruplar[gun]!)
              Card(
                margin: const EdgeInsets.only(bottom: 8),
                shape: RoundedRectangleBorder(
                    borderRadius: BorderRadius.circular(14)),
                child: ListTile(
                  leading: CircleAvatar(
                    backgroundColor:
                        const Color(0xFF2563EB).withValues(alpha: 0.12),
                    child: const Icon(Icons.menu_book,
                        color: Color(0xFF2563EB), size: 20),
                  ),
                  title: Text(
                    d.dersAdi,
                    style: const TextStyle(fontWeight: FontWeight.bold),
                  ),
                  subtitle: Text(
                    '${DersKayit.saatKisalt(d.baslangic)}-'
                    '${DersKayit.saatKisalt(d.bitis)} · ${d.sinif} · ${d.ogretmen}',
                    style: const TextStyle(fontSize: 12.5),
                  ),
                ),
              ),
            const SizedBox(height: 6),
          ],
        ],
      ),
    );
  }
}
