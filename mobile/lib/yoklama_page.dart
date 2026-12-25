import 'package:intl/intl.dart';
import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'ogrenci_page.dart';
import 'sb.dart';

/// Yoklama durumları: koda → görünen etiket.
const _durumlar = <String, String>{
  'var': 'Var',
  'yok': 'Yok',
  'gec': 'Gecikti',
  'izinli': 'İzinli',
};

/// Günlük yoklama ve etkinlik sayfası.
/// Sekmeler aynı öğrenci listesini ve tarih/ders/sınıf filtrelerini paylaşır.
class YoklamaPage extends StatefulWidget {
  const YoklamaPage({super.key, required this.cfg});

  final AppCfg cfg;

  @override
  State<YoklamaPage> createState() => _YoklamaPageState();
}

class _YoklamaPageState extends State<YoklamaPage>
    with SingleTickerProviderStateMixin {
  static DateTime _bugun() {
    final n = DateTime.now();
    return DateTime(n.year, n.month, n.day);
  }

  late final TabController _tc;

  DateTime _date = _bugun();
  List<DersSatiri> _dersler = [];
  String? _dersId; // null = Tüm gün
  List<Student> _students = [];
  String _sinif = ''; // boş = Tümü

  bool _loading = true;
  String? _error;
  bool _saving = false;
  bool _bildirim = false;

  // Sunucudan yüklenen son kayıtlar (öğrenci kimliğine göre)
  final _existingY = <String, YoklamaKaydi>{};
  final _existingE = <String, EtkinlikKaydi>{};

  // Bu oturumdaki değişiklikler
  final _durumMap = <String, String>{};
  final _notlarMap = <String, String>{};
  final _puanMap = <String, int>{};
  final _notlarEMap = <String, String>{};
  final _changed = <String>{};
  final _changedE = <String>{};

  @override
  void initState() {
    super.initState();
    _tc = TabController(length: 2, vsync: this);
    _loadStudents();
    _loadDers();
    _loadKayitlar(silent: true);
  }

  @override
  void dispose() {
    _tc.dispose();
    super.dispose();
  }

  // ------------------------------------------------------------ yükleyiciler

  String get _iso => DateFormat('yyyy-MM-dd').format(_date);

  String get _trTarih => DateFormat('dd.MM.yyyy', 'tr').format(_date);

  void _snack(String text) {
    if (!mounted) return;
    ScaffoldMessenger.of(context)
      ..clearSnackBars()
      ..showSnackBar(SnackBar(content: Text(text)));
  }

  Future<void> _loadStudents() async {
    if (_students.isEmpty) setState(() => _loading = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final rows = await sb.get(
          'students?select=*&kurum_kodu=eq.${Uri.encodeComponent(widget.cfg.kk)}'
          '&order=ad.asc');
      if (!mounted) return;
      setState(() {
        _students = (rows as List)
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

  /// Seçili tarihin hafta gününün ders programını yükler.
  Future<void> _loadDers() async {
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final rows = await sb.get(
          'ders_programi?select=*&kurum_kodu=eq.${Uri.encodeComponent(widget.cfg.kk)}'
          '&gun=eq.${_date.weekday}&order=baslangic');
      if (!mounted) return;
      setState(() {
        _dersler = (rows as List)
            .map((e) => DersSatiri.fromJson(Map<String, dynamic>.from(e)))
            .toList();
        if (_dersId != null && !_dersler.any((d) => d.id == _dersId)) {
          _dersId = null;
        }
      });
    } catch (_) {
      // Ders programı yoksa filtre olmadan devam edilir.
      if (mounted) setState(() => _dersler = []);
    }
  }

  /// Seçili tarih/ders için kayıtlı yoklama ve etkinlik satırlarını yükler;
  /// oturum içi değişiklikleri sıfırlar.
  Future<void> _loadKayitlar({bool silent = false}) async {
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final kk = Uri.encodeComponent(widget.cfg.kk);
      final tarih = _iso;
      final ders = _dersId;
      final dersEk = ders == null ? '' : '&ders_id=eq.${Uri.encodeComponent(ders)}';
      final yRows = ((await sb.get(
                  'yoklama?select=*&kurum_kodu=eq.$kk&tarih=eq.$tarih$dersEk'))
              as List)
          .map((e) => YoklamaKaydi.fromJson(Map<String, dynamic>.from(e)))
          .toList();
      final eRows = ((await sb.get(
                  'etkinlik?select=*&kurum_kodu=eq.$kk&tarih=eq.$tarih$dersEk'))
              as List)
          .map((e) => EtkinlikKaydi.fromJson(Map<String, dynamic>.from(e)))
          .toList();
      if (!mounted) return;
      setState(() {
        _existingY
          ..clear()
          ..addAll(_ogrenciByStudentY(yRows));
        _existingE
          ..clear()
          ..addAll(_ogrenciByStudentE(eRows));
        _durumMap.clear();
        _notlarMap.clear();
        _puanMap.clear();
        _notlarEMap.clear();
        _changed.clear();
        _changedE.clear();
        _loading = false;
      });
    } catch (e) {
      if (!mounted) return;
      setState(() => _loading = false);
      if (!silent) {
        _snack(trError(e.toString().replaceFirst('Exception: ', '')));
      }
    }
  }

  /// "Tüm gün" görünümünde bir öğrencinin birden fazla satırı olabilir;
  /// ders seçili değilken ders içi satır yerine günlük satırı tercih et.
  Map<String, YoklamaKaydi> _ogrenciByStudentY(List<YoklamaKaydi> rows) {
    final out = <String, YoklamaKaydi>{};
    for (final r in rows) {
      if (r.studentId.isEmpty) continue;
      final prev = out[r.studentId];
      if (prev == null || (prev.dersId.isNotEmpty && r.dersId.isEmpty)) {
        out[r.studentId] = r;
      }
    }
    return out;
  }

  Map<String, EtkinlikKaydi> _ogrenciByStudentE(List<EtkinlikKaydi> rows) {
    final out = <String, EtkinlikKaydi>{};
    for (final r in rows) {
      if (r.studentId.isEmpty) continue;
      final prev = out[r.studentId];
      if (prev == null || (prev.dersId.isNotEmpty && r.dersId.isEmpty)) {
        out[r.studentId] = r;
      }
    }
    return out;
  }

  // ------------------------------------------------------------ filtreler

  List<String> get _siniflar {
    final set = <String>{
      for (final s in _students)
        if (s.sinif.isNotEmpty) s.sinif,
    };
    return set.toList()..sort();
  }

  List<Student> get _filtreli => _sinif.isEmpty
      ? _students
      : _students.where((s) => s.sinif == _sinif).toList();

  Future<void> _pickDate() async {
    final secilen = await showDatePicker(
      context: context,
      initialDate: _date,
      firstDate: DateTime(2024, 1, 1),
      lastDate: DateTime(2035, 12, 31),
    );
    if (secilen == null || !mounted) return;
    final kirli = _changed.isNotEmpty || _changedE.isNotEmpty;
    setState(() {
      _date = DateTime(secilen.year, secilen.month, secilen.day);
      _dersId = null;
    });
    await _loadDers();
    await _loadKayitlar();
    if (kirli) _snack('Kaydedilmemiş değişiklikler iptal edildi.');
  }

  void _selectDers(String? id) {
    if (id == _dersId) return;
    final kirli = _changed.isNotEmpty || _changedE.isNotEmpty;
    setState(() => _dersId = id);
    _loadKayitlar();
    if (kirli) _snack('Kaydedilmemiş değişiklikler iptal edildi.');
  }

  void _selectSinif(String v) {
    if (v == _sinif) return;
    setState(() => _sinif = v);
  }

  Future<void> _ogrenciAc() async {
    await Navigator.of(context)
        .push<void>(MaterialPageRoute(builder: (_) => OgrenciPage(cfg: widget.cfg)));
    if (!mounted) return;
    await _loadStudents();
  }

  // ------------------------------------------------------------ durum işlemleri

  String _durumOf(Student s) =>
      _durumMap[s.id] ?? _existingY[s.id]?.durum ?? 'var';

  String _notlarOf(Student s) =>
      _notlarMap[s.id] ?? _existingY[s.id]?.notlar ?? '';

  int _puanOf(Student s) => _puanMap[s.id] ?? _existingE[s.id]?.puan ?? 3;

  String _notlarEOf(Student s) =>
      _notlarEMap[s.id] ?? _existingE[s.id]?.notlar ?? '';

  void _cycle(Student s) {
    const order = ['var', 'yok', 'gec', 'izinli'];
    final cur = _durumOf(s);
    final idx = order.indexOf(cur);
    final next = order[(idx < 0 ? 0 : idx + 1) % order.length];
    setState(() {
      _durumMap[s.id] = next;
      _changed.add(s.id);
    });
  }

  void _setPuan(Student s, int puan) {
    setState(() {
      _puanMap[s.id] = puan;
      _changedE.add(s.id);
    });
  }

  Future<void> _editYoklama(Student s) async {
    final res = await showDialog<Map<String, dynamic>>(
      context: context,
      builder: (_) => _YoklamaEditor(durum: _durumOf(s), notlar: _notlarOf(s)),
    );
    if (res == null || !mounted) return;
    setState(() {
      _durumMap[s.id] = (res['durum'] ?? 'var').toString();
      _notlarMap[s.id] = (res['notlar'] ?? '').toString();
      _changed.add(s.id);
    });
  }

  Future<void> _editEtkinlik(Student s) async {
    final res = await showDialog<Map<String, dynamic>>(
      context: context,
      builder: (_) =>
          _EtkinlikEditor(puan: _puanOf(s), notlar: _notlarEOf(s)),
    );
    if (res == null || !mounted) return;
    setState(() {
      _puanMap[s.id] = int.tryParse('${res['puan']}') ?? 3;
      _notlarEMap[s.id] = (res['notlar'] ?? '').toString();
      _changedE.add(s.id);
    });
  }

  // ------------------------------------------------------------ kaydet

  Future<void> _kaydet() async {
    if (_saving) return;
    if (_changed.isEmpty && _changedE.isEmpty) {
      _snack('Kaydedilecek değişiklik yok.');
      return;
    }
    setState(() => _saving = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      var ySay = 0;
      var eSay = 0;
      for (final sid in _changed) {
        final body = <String, dynamic>{
          'durum': _durumMap[sid] ?? 'var',
          'notlar': _notlarMap[sid] ?? '',
          'alan': widget.cfg.email,
        };
        final prev = _existingY[sid];
        if (prev != null) {
          await sb.patch(
              'yoklama?id=eq.${Uri.encodeComponent(prev.id)}', body);
        } else {
          await sb.post('yoklama', {
            ...body,
            'kurum_kodu': widget.cfg.kk,
            'student_id': sid,
            'tarih': _iso,
            if (_dersId != null) 'ders_id': _dersId,
          });
        }
        ySay++;
      }
      for (final sid in _changedE) {
        final body = <String, dynamic>{
          'puan': _puanMap[sid] ?? 3,
          'notlar': _notlarEMap[sid] ?? '',
          'alan': widget.cfg.email,
        };
        final prev = _existingE[sid];
        if (prev != null) {
          await sb.patch(
              'etkinlik?id=eq.${Uri.encodeComponent(prev.id)}', body);
        } else {
          await sb.post('etkinlik', {
            ...body,
            'kurum_kodu': widget.cfg.kk,
            'student_id': sid,
            'tarih': _iso,
            if (_dersId != null) 'ders_id': _dersId,
          });
        }
        eSay++;
      }
      if (!mounted) return;
      setState(() => _saving = false);
      await _loadKayitlar(silent: true);
      _snack('✓ $ySay yoklama, $eSay etkinlik kaydedildi.');
    } catch (e) {
      if (!mounted) return;
      setState(() => _saving = false);
      _snack(trError(e.toString().replaceFirst('Exception: ', '')));
    }
  }

  // ------------------------------------------------------------ gün sonu bildirimi

  /// Aynı öğrenci/tarih/ürün için daha önce bildirim gönderilip gönderilmediğini
  /// kontrol eder (başlıkta tarih aranır).
  Future<bool> _bildirimVarMi(Sb sb, String sid, String tip, String tarih) async {
    final rows = (await sb.get(
            'veli_bildirim?select=baslik&student_id=eq.${Uri.encodeComponent(sid)}'
            '&tip=eq.$tip')) as List;
    for (final r in rows) {
      final baslik = Map<String, dynamic>.from(r)['baslik'] ?? '';
      if (baslik.toString().contains(tarih)) return true;
    }
    return false;
  }

  String _adOf(String sid) {
    for (final s in _students) {
      if (s.id == sid) return s.ad;
    }
    return 'Öğrenci';
  }

  Future<void> _gunSonuBildirimi() async {
    if (_bildirim) return;
    setState(() => _bildirim = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final kk = Uri.encodeComponent(widget.cfg.kk);
      final tarih = _trTarih;
      final yokRows = ((await sb.get(
                  'yoklama?select=student_id,durum&kurum_kodu=eq.$kk&tarih=eq.$_iso'))
              as List)
          .map((e) => Map<String, dynamic>.from(e))
          .toList();
      final etkRows = ((await sb.get(
                  'etkinlik?select=student_id,puan&kurum_kodu=eq.$kk&tarih=eq.$_iso'))
              as List)
          .map((e) => Map<String, dynamic>.from(e))
          .toList();

      var gonderilen = 0;
      var atlanan = 0;

      for (final r in yokRows) {
        final durum = (r['durum'] ?? '').toString();
        if (durum != 'yok' && durum != 'gec') continue;
        final sid = (r['student_id'] ?? '').toString();
        if (sid.isEmpty) continue;
        if (await _bildirimVarMi(sb, sid, 'yoklama', tarih)) {
          atlanan++;
          continue;
        }
        final ad = _adOf(sid);
        final icerik = durum == 'yok'
            ? '$ad $tarih tarihinde derse katılmadı. (Durum: Yok)'
            : '$ad $tarih tarihinde derse geç kaldı. (Durum: Geçikti)';
        await sb.post('veli_bildirim', {
          'kurum_kodu': widget.cfg.kk,
          'student_id': sid,
          'tip': 'yoklama',
          'baslik': 'Devamsızlık — $tarih',
          'icerik': icerik,
        });
        gonderilen++;
      }

      for (final r in etkRows) {
        final sid = (r['student_id'] ?? '').toString();
        if (sid.isEmpty) continue;
        if (await _bildirimVarMi(sb, sid, 'etkinlik', tarih)) {
          atlanan++;
          continue;
        }
        final puan = int.tryParse('${r['puan']}') ?? 0;
        await sb.post('veli_bildirim', {
          'kurum_kodu': widget.cfg.kk,
          'student_id': sid,
          'tip': 'etkinlik',
          'baslik': 'Etkinlik — $tarih',
          'icerik': '${_adOf(sid)}: Etkinlik katılım puanı: $puan/5',
        });
        gonderilen++;
      }

      if (!mounted) return;
      setState(() => _bildirim = false);
      final kirli = _changed.isNotEmpty || _changedE.isNotEmpty;
      await showDialog<void>(
        context: context,
        builder: (ctx) => AlertDialog(
          title: const Text('Gün Sonu Veli Bildirimi'),
          content: Text(
            '$gonderilen öğrenci için bildirim gönderildi.\n'
            '$atlanan öğrenci zaten gönderildi.'
            '${kirli ? '\n\nKaydedilmemiş değişiklikler bildirime dahil edilmedi.' : ''}',
          ),
          actions: [
            FilledButton(
              onPressed: () => Navigator.of(ctx).pop(),
              child: const Text('Tamam'),
            ),
          ],
        ),
      );
    } catch (e) {
      if (!mounted) return;
      setState(() => _bildirim = false);
      _snack(trError(e.toString().replaceFirst('Exception: ', '')));
    }
  }

  // ------------------------------------------------------------ görünüm

  @override
  Widget build(BuildContext context) {
    return Column(
      children: [
        _buildFilters(),
        Material(
          color: const Color(0xFFF1F5F9),
          child: TabBar(
            controller: _tc,
            tabs: const [Tab(text: 'Yoklama'), Tab(text: 'Etkinlik')],
          ),
        ),
        Expanded(
          child: TabBarView(
            controller: _tc,
            children: [_yoklamaListesi(), _etkinlikListesi()],
          ),
        ),
        _buildActions(),
      ],
    );
  }

  Widget _buildFilters() {
    final siniflar = _siniflar;
    return Padding(
      padding: const EdgeInsets.fromLTRB(12, 8, 4, 2),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Row(
            children: [
              Expanded(
                child: Row(
                  children: [
                    OutlinedButton.icon(
                      onPressed: _pickDate,
                      icon: const Icon(Icons.calendar_today, size: 16),
                      label: Text(
                          DateFormat('d MMM y, EEEE', 'tr').format(_date)),
                    ),
                    if (_dersler.isNotEmpty) ...[
                      const SizedBox(width: 8),
                      Expanded(
                        child: SingleChildScrollView(
                          scrollDirection: Axis.horizontal,
                          child: Row(children: _dersCipleri()),
                        ),
                      ),
                    ],
                  ],
                ),
              ),
              IconButton(
                tooltip: 'Öğrenci yönetimi',
                icon: const Icon(Icons.person_add),
                onPressed: _ogrenciAc,
              ),
            ],
          ),
          const SizedBox(height: 4),
          SingleChildScrollView(
            scrollDirection: Axis.horizontal,
            child: Row(children: _sinifCipleri(siniflar)),
          ),
        ],
      ),
    );
  }

  List<Widget> _dersCipleri() {
    final out = <Widget>[
      ChoiceChip(
        label: const Text('Tüm gün'),
        selected: _dersId == null,
        onSelected: (_) => _selectDers(null),
      ),
      const SizedBox(width: 6),
    ];
    for (final d in _dersler) {
      out.add(ChoiceChip(
        label: Text(d.dersAdi + (d.sinif.isEmpty ? '' : ' · ${d.sinif}')),
        selected: _dersId == d.id,
        onSelected: (_) => _selectDers(d.id),
      ));
      out.add(const SizedBox(width: 6));
    }
    return out;
  }

  List<Widget> _sinifCipleri(List<String> siniflar) {
    final out = <Widget>[
      ChoiceChip(
        label: const Text('Tümü'),
        selected: _sinif.isEmpty,
        onSelected: (_) => _selectSinif(''),
      ),
      const SizedBox(width: 6),
    ];
    for (final s in siniflar) {
      out.add(ChoiceChip(
        label: Text(s),
        selected: _sinif == s,
        onSelected: (_) => _selectSinif(s),
      ));
      out.add(const SizedBox(width: 6));
    }
    return out;
  }

  Widget _buildActions() {
    return Padding(
      padding: const EdgeInsets.fromLTRB(12, 6, 12, 12),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.stretch,
        children: [
          FilledButton.icon(
            onPressed: _saving ? null : _kaydet,
            icon: _saving
                ? const SizedBox(
                    width: 16,
                    height: 16,
                    child: CircularProgressIndicator(strokeWidth: 2),
                  )
                : const Icon(Icons.save),
            label: const Text('Kaydet'),
            style: FilledButton.styleFrom(
              padding: const EdgeInsets.symmetric(vertical: 12),
            ),
          ),
          const SizedBox(height: 8),
          FilledButton.icon(
            onPressed: _bildirim ? null : _gunSonuBildirimi,
            icon: _bildirim
                ? const SizedBox(
                    width: 16,
                    height: 16,
                    child: CircularProgressIndicator(strokeWidth: 2),
                  )
                : const Icon(Icons.notifications_active),
            label: const Text('Gün Sonu Veli Bildirimi Gönder'),
            style: FilledButton.styleFrom(
              backgroundColor: const Color(0xFF7C3AED),
              padding: const EdgeInsets.symmetric(vertical: 12),
            ),
          ),
        ],
      ),
    );
  }

  Widget _yoklamaListesi() =>
      _liste((s) => _yoklamaSatiri(s), 'Dokun: durum değiştir · Uzun bas: not ekle');

  Widget _etkinlikListesi() =>
      _liste((s) => _etkinlikSatiri(s), 'Dokunarak puan ver · Uzun bas: not ekle');

  Widget _liste(Widget Function(Student) satir, String ipucu) {
    if (_loading && _students.isEmpty) {
      return const Center(child: CircularProgressIndicator());
    }
    if (_error != null && _students.isEmpty) {
      return ListView(
        children: [
          const SizedBox(height: 60),
          Icon(Icons.cloud_off, size: 56, color: Colors.grey.shade400),
          const SizedBox(height: 12),
          Text(_error!,
              textAlign: TextAlign.center,
              style: const TextStyle(color: Color(0xFF64748B))),
          const SizedBox(height: 12),
          Center(
            child: OutlinedButton(
              onPressed: _loadStudents,
              child: const Text('Tekrar Dene'),
            ),
          ),
        ],
      );
    }
    final list = _filtreli;
    if (list.isEmpty) {
      return ListView(
        children: [
          const SizedBox(height: 60),
          Icon(Icons.people_outline, size: 56, color: Colors.grey.shade400),
          const SizedBox(height: 12),
          Text(
            _students.isEmpty
                ? 'Kayıtlı öğrenci yok.\nÖğrenci yönetimi düğmesiyle öğrenci ekleyin.'
                : 'Bu sınıfta öğrenci yok.\nFarklı bir sınıf seçin.',
            textAlign: TextAlign.center,
            style: const TextStyle(color: Color(0xFF64748B)),
          ),
        ],
      );
    }
    return ListView.builder(
      padding: const EdgeInsets.fromLTRB(12, 8, 12, 4),
      itemCount: list.length + 1,
      itemBuilder: (ctx, i) {
        if (i == list.length) {
          return Padding(
            padding: const EdgeInsets.only(top: 6, bottom: 4),
            child: Text(
              ipucu,
              textAlign: TextAlign.center,
              style: const TextStyle(color: Color(0xFF94A3B8), fontSize: 11),
            ),
          );
        }
        return satir(list[i]);
      },
    );
  }

  Widget _yoklamaSatiri(Student s) {
    final durum = _durumOf(s);
    return Card(
      margin: const EdgeInsets.only(bottom: 8),
      child: InkWell(
        borderRadius: BorderRadius.circular(12),
        onTap: () => _cycle(s),
        onLongPress: () => _editYoklama(s),
        child: Padding(
          padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
          child: Row(
            children: [
              _avatar(s),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      s.ad,
                      style: const TextStyle(
                          fontWeight: FontWeight.w600, fontSize: 15),
                    ),
                    if (_altBaslik(s).isNotEmpty) ...[
                      const SizedBox(height: 2),
                      Text(
                        _altBaslik(s),
                        maxLines: 2,
                        overflow: TextOverflow.ellipsis,
                        style: const TextStyle(
                            color: Color(0xFF64748B), fontSize: 12),
                      ),
                    ],
                  ],
                ),
              ),
              const SizedBox(width: 8),
              _durumCip(durum),
            ],
          ),
        ),
      ),
    );
  }

  Widget _etkinlikSatiri(Student s) {
    final not = _notlarEOf(s);
    return Card(
      margin: const EdgeInsets.only(bottom: 8),
      child: InkWell(
        borderRadius: BorderRadius.circular(12),
        onLongPress: () => _editEtkinlik(s),
        child: Padding(
          padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 10),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              Row(
                children: [
                  _avatar(s),
                  const SizedBox(width: 12),
                  Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Text(
                          s.ad,
                          style: const TextStyle(
                              fontWeight: FontWeight.w600, fontSize: 15),
                        ),
                        if (_altBaslik(s).isNotEmpty) ...[
                          const SizedBox(height: 2),
                          Text(
                            _altBaslik(s),
                            maxLines: 2,
                            overflow: TextOverflow.ellipsis,
                            style: const TextStyle(
                                color: Color(0xFF64748B), fontSize: 12),
                          ),
                        ],
                      ],
                    ),
                  ),
                ],
              ),
              const SizedBox(height: 8),
              Row(
                mainAxisAlignment: MainAxisAlignment.end,
                children: [
                  if (not.isNotEmpty) ...[
                    const Icon(Icons.notes,
                        size: 14, color: Color(0xFF94A3B8)),
                    const SizedBox(width: 6),
                  ],
                  _puanSecici(_puanOf(s), (v) => _setPuan(s, v)),
                ],
              ),
            ],
          ),
        ),
      ),
    );
  }

  String _altBaslik(Student s) {
    final not = _notlarOf(s);
    return <String>[
      if (s.sinif.isNotEmpty) 'Sınıf: ${s.sinif}',
      if (not.isNotEmpty) 'Not: $not',
    ].join('  ·  ');
  }

  Widget _avatar(Student s) {
    return CircleAvatar(
      backgroundColor: const Color(0xFFDBEAFE),
      child: Text(
        s.ad.isEmpty ? '?' : s.ad.substring(0, 1).toUpperCase(),
        style: const TextStyle(
            color: Color(0xFF2563EB), fontWeight: FontWeight.w600),
      ),
    );
  }

  Widget _durumCip(String durum) {
    final Color fg;
    final Color bg;
    switch (durum) {
      case 'yok':
        fg = const Color(0xFFDC2626);
        bg = const Color(0xFFFEE2E2);
      case 'gec':
        fg = const Color(0xFFEA580C);
        bg = const Color(0xFFFFEDD5);
      case 'izinli':
        fg = const Color(0xFF2563EB);
        bg = const Color(0xFFDBEAFE);
      default:
        fg = const Color(0xFF16A34A);
        bg = const Color(0xFFDCFCE7);
    }
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 5),
      decoration: BoxDecoration(
        color: bg,
        borderRadius: BorderRadius.circular(20),
      ),
      child: Text(
        _durumlar[durum] ?? durum,
        style: TextStyle(
            color: fg, fontWeight: FontWeight.w600, fontSize: 12),
      ),
    );
  }

  Widget _puanSecici(int puan, ValueChanged<int> onChanged) {
    return Wrap(
      spacing: 4,
      runSpacing: 4,
      children: [
        for (var i = 0; i <= 5; i++)
          GestureDetector(
            onTap: () => onChanged(i),
            child: Container(
              width: 26,
              height: 26,
              alignment: Alignment.center,
              decoration: BoxDecoration(
                color: i == puan
                    ? const Color(0xFF2563EB)
                    : const Color(0xFFF1F5F9),
                borderRadius: BorderRadius.circular(8),
              ),
              child: Text(
                '$i',
                style: TextStyle(
                  fontSize: 12,
                  fontWeight: FontWeight.w600,
                  color: i == puan ? Colors.white : const Color(0xFF475569),
                ),
              ),
            ),
          ),
      ],
    );
  }
}

/// Yoklama durumu + not düzenleme penceresi.
class _YoklamaEditor extends StatefulWidget {
  const _YoklamaEditor({required this.durum, required this.notlar});

  final String durum;
  final String notlar;

  @override
  State<_YoklamaEditor> createState() => _YoklamaEditorState();
}

class _YoklamaEditorState extends State<_YoklamaEditor> {
  late String _durum;
  late final TextEditingController _notlar;

  @override
  void initState() {
    super.initState();
    _durum = _durumlar.containsKey(widget.durum) ? widget.durum : 'var';
    _notlar = TextEditingController(text: widget.notlar);
  }

  @override
  void dispose() {
    _notlar.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return AlertDialog(
      title: const Text('Yoklama Kaydı'),
      content: SizedBox(
        width: 340,
        child: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            DropdownButtonFormField<String>(
              initialValue: _durum,
              decoration: const InputDecoration(
                labelText: 'Durum',
                border: OutlineInputBorder(),
              ),
              items: [
                for (final e in _durumlar.entries)
                  DropdownMenuItem(value: e.key, child: Text(e.value)),
              ],
              onChanged: (v) => setState(() => _durum = v ?? 'var'),
            ),
            const SizedBox(height: 12),
            TextField(
              controller: _notlar,
              maxLines: 3,
              decoration: const InputDecoration(
                labelText: 'Notlar (isteğe bağlı)',
                hintText: 'Örn: Aileye bilgi verildi',
                border: OutlineInputBorder(),
              ),
            ),
          ],
        ),
      ),
      actions: [
        TextButton(
          onPressed: () => Navigator.of(context).pop(),
          child: const Text('Vazgeç'),
        ),
        FilledButton(
          onPressed: () =>
              Navigator.of(context).pop({'durum': _durum, 'notlar': _notlar.text}),
          child: const Text('Kaydet'),
        ),
      ],
    );
  }
}

/// Etkinlik puanı + not düzenleme penceresi.
class _EtkinlikEditor extends StatefulWidget {
  const _EtkinlikEditor({required this.puan, required this.notlar});

  final int puan;
  final String notlar;

  @override
  State<_EtkinlikEditor> createState() => _EtkinlikEditorState();
}

class _EtkinlikEditorState extends State<_EtkinlikEditor> {
  late int _puan;
  late final TextEditingController _notlar;

  @override
  void initState() {
    super.initState();
    _puan = widget.puan.clamp(0, 5);
    _notlar = TextEditingController(text: widget.notlar);
  }

  @override
  void dispose() {
    _notlar.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return AlertDialog(
      title: const Text('Etkinlik Kaydı'),
      content: SizedBox(
        width: 340,
        child: Column(
          mainAxisSize: MainAxisSize.min,
          crossAxisAlignment: CrossAxisAlignment.stretch,
          children: [
            const Text('Katılım puanı (0–5)',
                style: TextStyle(color: Color(0xFF64748B), fontSize: 13)),
            const SizedBox(height: 8),
            Wrap(
              spacing: 6,
              runSpacing: 6,
              children: [
                for (var i = 0; i <= 5; i++)
                  ChoiceChip(
                    label: Text('$i'),
                    selected: _puan == i,
                    onSelected: (_) => setState(() => _puan = i),
                  ),
              ],
            ),
            const SizedBox(height: 12),
            TextField(
              controller: _notlar,
              maxLines: 2,
              decoration: const InputDecoration(
                labelText: 'Not (isteğe bağlı)',
                hintText: 'Örn: Robotik atölyesi',
                border: OutlineInputBorder(),
              ),
            ),
          ],
        ),
      ),
      actions: [
        TextButton(
          onPressed: () => Navigator.of(context).pop(),
          child: const Text('Vazgeç'),
        ),
        FilledButton(
          onPressed: () =>
              Navigator.of(context).pop({'puan': _puan, 'notlar': _notlar.text}),
          child: const Text('Kaydet'),
        ),
      ],
    );
  }
}
