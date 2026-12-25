import 'package:flutter/services.dart';
import 'package:intl/intl.dart';
import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'sb.dart';

/// Kurum duyurularını listeler; yeni duyuru ekler ve siler.
class DuyurularPage extends StatefulWidget {
  const DuyurularPage({super.key, required this.cfg});

  final AppCfg cfg;

  @override
  State<DuyurularPage> createState() => _DuyurularPageState();
}

class _DuyurularPageState extends State<DuyurularPage> {
  List<Duyuru> _items = [];
  String? _error;
  bool _loading = true;

  // Klavye ile seçim (ok tuşları / Enter / Delete)
  int _sel = 0;
  final _keys = <GlobalKey>[];

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load({bool silent = false}) async {
    if (!silent && _items.isEmpty) setState(() => _loading = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final rows = await sb.get(
          'duyurular?select=id,baslik,icerik,created_at'
          '&kurum_kodu=eq.${Uri.encodeComponent(widget.cfg.kk)}'
          '&order=created_at.desc&limit=30');
      if (!mounted) return;
      setState(() {
        _items = (rows as List)
            .map((e) => Duyuru.fromJson(Map<String, dynamic>.from(e)))
            .toList();
        if (_keys.length != _items.length) {
          _keys
            ..clear()
            ..addAll(List.generate(_items.length, (_) => GlobalKey()));
        }
        if (_sel >= _items.length) {
          _sel = _items.isEmpty ? 0 : _items.length - 1;
        }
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

  // ------------------------------------------------------------ klavye

  KeyEventResult _onKey(FocusNode node, KeyEvent e) {
    final isDown = e is KeyDownEvent;
    final isRepeat = e is KeyRepeatEvent;
    if (!isDown && !isRepeat) return KeyEventResult.ignored;
    final k = e.logicalKey;
    final isArrow = k == LogicalKeyboardKey.arrowDown ||
        k == LogicalKeyboardKey.arrowRight ||
        k == LogicalKeyboardKey.arrowUp ||
        k == LogicalKeyboardKey.arrowLeft;
    if (isArrow) {
      final down = k == LogicalKeyboardKey.arrowDown ||
          k == LogicalKeyboardKey.arrowRight;
      _move(down ? 1 : -1);
      return KeyEventResult.handled;
    }
    if (!isDown) return KeyEventResult.ignored;
    if (k == LogicalKeyboardKey.enter ||
        k == LogicalKeyboardKey.numpadEnter ||
        k == LogicalKeyboardKey.space) {
      if (_items.isEmpty) return KeyEventResult.handled;
      _showDetail(_items[_sel.clamp(0, _items.length - 1)]);
      return KeyEventResult.handled;
    }
    if (k == LogicalKeyboardKey.delete || k == LogicalKeyboardKey.backspace) {
      if (_items.isEmpty) return KeyEventResult.handled;
      _delete(_items[_sel.clamp(0, _items.length - 1)]);
      return KeyEventResult.handled;
    }
    return KeyEventResult.ignored;
  }

  void _move(int dir) {
    if (_items.isEmpty) return;
    final next = (_sel + dir).clamp(0, _items.length - 1);
    if (next == _sel) return;
    setState(() => _sel = next);
    WidgetsBinding.instance.addPostFrameCallback((_) {
      if (!mounted || _sel >= _keys.length) return;
      final ctx = _keys[_sel].currentContext;
      if (ctx != null) {
        Scrollable.ensureVisible(
          ctx,
          duration: const Duration(milliseconds: 180),
          curve: Curves.easeOut,
          alignment: 0.15,
        );
      }
    });
  }

  /// Enter: duyuruyu tam içerikle açar.
  Future<void> _showDetail(Duyuru d) async {
    await showDialog<void>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: Text(d.baslik),
        content: SingleChildScrollView(
          child: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.start,
            children: [
              if (d.icerik.isNotEmpty)
                Text(d.icerik)
              else
                const Text('İçerik yok.',
                    style: TextStyle(color: Color(0xFF94A3B8))),
              if (_fmt(d.createdAt).isNotEmpty) ...[
                const SizedBox(height: 12),
                Text(
                  _fmt(d.createdAt),
                  style: const TextStyle(
                      fontSize: 12, color: Color(0xFF94A3B8)),
                ),
              ],
            ],
          ),
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(ctx).pop(),
            child: const Text('Kapat'),
          ),
          FilledButton(
            style: FilledButton.styleFrom(
                backgroundColor: const Color(0xFFDC2626)),
            onPressed: () {
              Navigator.of(ctx).pop();
              _delete(d);
            },
            child: const Text('Sil'),
          ),
        ],
      ),
    );
  }

  String _fmt(DateTime? t) {
    if (t == null) return '';
    return DateFormat('dd.MM.yyyy  HH:mm').format(t);
  }

  Future<void> _add() async {
    final titleCtrl = TextEditingController();
    final bodyCtrl = TextEditingController();
    final ok = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Yeni Duyuru'),
        content: Column(
          mainAxisSize: MainAxisSize.min,
          children: [
            TextField(
              controller: titleCtrl,
              autofocus: true,
              maxLength: 120,
              decoration: const InputDecoration(
                labelText: 'Başlık',
                border: OutlineInputBorder(),
                counterText: '',
              ),
            ),
            const SizedBox(height: 10),
            TextField(
              controller: bodyCtrl,
              maxLines: 3,
              maxLength: 1000,
              decoration: const InputDecoration(
                labelText: 'Metin (isteğe bağlı)',
                border: OutlineInputBorder(),
                counterText: '',
              ),
            ),
          ],
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(ctx).pop(false),
            child: const Text('Vazgeç'),
          ),
          FilledButton(
            onPressed: () => Navigator.of(ctx).pop(true),
            child: const Text('Yayınla'),
          ),
        ],
      ),
    );
    if (ok != true) return;
    if (!mounted) return;

    final title = titleCtrl.text.trim();
    final body = bodyCtrl.text.trim();
    if (title.isEmpty) {
      ScaffoldMessenger.of(context).showSnackBar(
        const SnackBar(content: Text('Duyuru başlığı yazın.')),
      );
      return;
    }
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      await sb.post('duyurular', {
        'baslik': title,
        'icerik': body,
        'kurum_kodu': widget.cfg.kk,
      });
      if (mounted) {
        ScaffoldMessenger.of(context)
            .showSnackBar(const SnackBar(content: Text('✓ Duyuru yayınlandı.')));
        _load(silent: true);
      }
    } catch (e) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(content: Text(e.toString().replaceFirst('Exception: ', ''))),
        );
      }
    }
  }

  Future<void> _delete(Duyuru d) async {
    final sure = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Duyuruyu sil'),
        content: Text('"${d.baslik}" silinsin mi?'),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(ctx).pop(false),
            child: const Text('Vazgeç'),
          ),
          FilledButton(
            style: FilledButton.styleFrom(backgroundColor: const Color(0xFFDC2626)),
            onPressed: () => Navigator.of(ctx).pop(true),
            child: const Text('Sil'),
          ),
        ],
      ),
    );
    if (sure != true) return;
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      await sb.del('duyurular?id=eq.${Uri.encodeComponent(d.id)}');
      if (mounted) {
        ScaffoldMessenger.of(context)
            .showSnackBar(const SnackBar(content: Text('Duyuru silindi.')));
        _load(silent: true);
      }
    } catch (e) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(content: Text(e.toString().replaceFirst('Exception: ', ''))),
        );
      }
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      backgroundColor: Colors.transparent,
      floatingActionButton: FloatingActionButton.extended(
        onPressed: _add,
        icon: const Icon(Icons.add),
        label: const Text('Duyuru'),
      ),
      body: Focus(
        autofocus: true,
        onKeyEvent: _onKey,
        child: RefreshIndicator(
        onRefresh: () => _load(),
        child: _loading && _items.isEmpty
            ? const Center(child: CircularProgressIndicator())
            : _error != null && _items.isEmpty
                ? ListView(
                    children: [
                      const SizedBox(height: 80),
                      Icon(Icons.cloud_off, size: 56, color: Colors.grey.shade400),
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
                        padding: const EdgeInsets.only(bottom: 90),
                        children: [
                          const SizedBox(height: 80),
                          Icon(Icons.campaign_outlined,
                              size: 56, color: Colors.grey.shade400),
                          const SizedBox(height: 12),
                          const Text(
                            'Henüz duyuru yok.\nSağ alttaki düğmeyle ilk duyurunuzu yayınlayın.',
                            textAlign: TextAlign.center,
                            style: TextStyle(color: Color(0xFF64748B)),
                          ),
                        ],
                      )
                    : ListView.builder(
                        padding: const EdgeInsets.fromLTRB(12, 12, 12, 88),
                        itemCount: _items.length + 1,
                        itemBuilder: (ctx, i) {
                          if (i == _items.length) {
                            return const Padding(
                              padding: EdgeInsets.only(top: 6),
                              child: Text(
                                '↑ ↓ seç · Enter aç · Delete sil',
                                textAlign: TextAlign.center,
                                style: TextStyle(
                                    color: Color(0xFF94A3B8), fontSize: 11),
                              ),
                            );
                          }
                          final d = _items[i];
                          return KeyedSubtree(
                            key: _keys[i],
                            child: Card(
                              margin: const EdgeInsets.only(bottom: 10),
                              shape: RoundedRectangleBorder(
                                borderRadius: BorderRadius.circular(14),
                                side: i == _sel
                                    ? const BorderSide(
                                        color: Color(0xFF2563EB), width: 2)
                                    : BorderSide.none,
                              ),
                              color:
                                  i == _sel ? const Color(0xFFEFF6FF) : null,
                              child: ListTile(
                                onTap: () {
                                  setState(() => _sel = i);
                                  _showDetail(d);
                                },
                                leading: const Icon(Icons.campaign,
                                    color: Color(0xFFF59E0B)),
                                title: Text(
                                  d.baslik,
                                  style: const TextStyle(
                                      fontWeight: FontWeight.bold),
                                ),
                                subtitle: Column(
                                  crossAxisAlignment: CrossAxisAlignment.start,
                                  children: [
                                    if (d.icerik.isNotEmpty)
                                      Padding(
                                        padding:
                                            const EdgeInsets.only(top: 4),
                                        child: Text(d.icerik),
                                      ),
                                    if (_fmt(d.createdAt).isNotEmpty)
                                      Padding(
                                        padding:
                                            const EdgeInsets.only(top: 6),
                                        child: Text(
                                          _fmt(d.createdAt),
                                          style: const TextStyle(
                                              fontSize: 11,
                                              color: Color(0xFF94A3B8)),
                                        ),
                                      ),
                                  ],
                                ),
                                trailing: IconButton(
                                  icon: const Icon(Icons.delete_outline,
                                      color: Color(0xFF94A3B8)),
                                  onPressed: () => _delete(d),
                                ),
                              ),
                            ),
                          );
                        },
                      ),
        ),
      ),
    );
  }
}
