import 'dart:async';

import 'package:flutter/services.dart';
import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'sb.dart';

/// Kurumun bilgisayarlarını listeler; kilitle/kilidi aç komutları gönderir.
class DevicesPage extends StatefulWidget {
  const DevicesPage({super.key, required this.cfg});

  final AppCfg cfg;

  @override
  State<DevicesPage> createState() => _DevicesPageState();
}

class _DevicesPageState extends State<DevicesPage> {
  List<Device> _devices = [];
  String? _error;
  bool _loading = true;
  bool _sending = false;
  Timer? _timer;
  final _scrollCtrl = ScrollController();

  // Klavye ile seçim (ok tuşları / Enter / Delete)
  int _sel = 0;
  final _keys = <GlobalKey>[];

  @override
  void initState() {
    super.initState();
    _load();
    // Çevrimiçi durumu her 5 saniyede tazelenir
    _timer = Timer.periodic(const Duration(seconds: 5), (_) => _load(silent: true));
  }

  @override
  void dispose() {
    _timer?.cancel();
    _scrollCtrl.dispose();
    super.dispose();
  }

  Future<void> _load({bool silent = false}) async {
    if (!silent && _devices.isEmpty) setState(() => _loading = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final rows = await sb.get(
          'devices?select=*&kurum_kodu=eq.${Uri.encodeComponent(widget.cfg.kk)}'
          '&order=name.asc');
      if (!mounted) return;
      setState(() {
        _devices = (rows as List)
            .map((e) => Device.fromJson(Map<String, dynamic>.from(e)))
            .toList();
        if (_keys.length != _devices.length) {
          _keys
            ..clear()
            ..addAll(List.generate(_devices.length, (_) => GlobalKey()));
        }
        if (_sel >= _devices.length) {
          _sel = _devices.isEmpty ? 0 : _devices.length - 1;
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
    if (isArrow && (isDown || isRepeat)) {
      final down = k == LogicalKeyboardKey.arrowDown ||
          k == LogicalKeyboardKey.arrowRight;
      _move(down ? 1 : -1);
      return KeyEventResult.handled;
    }
    if (!isDown) return KeyEventResult.ignored; // Enter/Delete tekrarlanmasın
    if (k == LogicalKeyboardKey.enter ||
        k == LogicalKeyboardKey.numpadEnter ||
        k == LogicalKeyboardKey.space) {
      if (_devices.isEmpty) return KeyEventResult.handled;
      _toggleLock(_devices[_sel.clamp(0, _devices.length - 1)]);
      return KeyEventResult.handled;
    }
    if (k == LogicalKeyboardKey.delete ||
        k == LogicalKeyboardKey.backspace) {
      if (_devices.isEmpty) return KeyEventResult.handled;
      _confirmDelete(_devices[_sel.clamp(0, _devices.length - 1)]);
      return KeyEventResult.handled;
    }
    return KeyEventResult.ignored;
  }

  void _move(int dir) {
    if (_devices.isEmpty) return;
    final next = (_sel + dir).clamp(0, _devices.length - 1);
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

  Future<void> _confirmDelete(Device d) async {
    final ok = await showDialog<bool>(
      context: context,
      builder: (ctx) => AlertDialog(
        title: const Text('Cihaz kaydını sil'),
        content: Text(
            '"${d.name}" kurumunuzdan kaldırılsın mı?\n\n'
            'Bilgisayar yeniden bağlandığında kaydı oluşturulur.'),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(ctx).pop(false),
            child: const Text('Vazgeç'),
          ),
          FilledButton(
            style: FilledButton.styleFrom(
                backgroundColor: const Color(0xFFDC2626)),
            onPressed: () => Navigator.of(ctx).pop(true),
            child: const Text('Sil'),
          ),
        ],
      ),
    );
    if (ok != true || !mounted) return;
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      await sb.del('devices?id=eq.${Uri.encodeComponent(d.id)}');
      if (mounted) {
        ScaffoldMessenger.of(context)
          ..clearSnackBars()
          ..showSnackBar(
              SnackBar(content: Text('"${d.name}" silindi.')));
        await _load(silent: true);
      }
    } catch (e) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
              content: Text(e.toString().replaceFirst('Exception: ', ''))),
        );
      }
    }
  }

  Future<void> _toggleLock(Device d) async {
    if (_sending) return;
    setState(() => _sending = true);
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final type = d.locked ? 'unlock' : 'lock';
      await sb.post('commands', {
        'device_id': d.id,
        'type': type,
        'payload': <String, dynamic>{},
      });
      // Yerel durumu güncelle, sonra sunucudan tazele
      setState(() {
        _devices = _devices
            .map((x) => x.id == d.id
                ? Device(
                    id: x.id,
                    name: x.name,
                    role: x.role,
                    os: x.os,
                    ip: x.ip,
                    appVersion: x.appVersion,
                    lastSeen: x.lastSeen,
                    locked: type == 'lock',
                    taskGuard: x.taskGuard,
                    kurumKodu: x.kurumKodu,
                  )
                : x)
            .toList();
      });
      if (mounted) {
        ScaffoldMessenger.of(context)
          ..clearSnackBars()
          ..showSnackBar(SnackBar(
            content: Text(type == 'lock'
                ? '🔒 ${d.name} kilitlendi'
                : '🔓 ${d.name} kilidi açıldı'),
          ));
      }
      unawaited(_load(silent: true));
    } catch (e) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(content: Text(e.toString().replaceFirst('Exception: ', ''))),
        );
      }
    } finally {
      if (mounted) setState(() => _sending = false);
    }
  }

  @override
  Widget build(BuildContext context) {
    return Focus(
      autofocus: true,
      onKeyEvent: _onKey,
      child: RefreshIndicator(
        onRefresh: () => _load(),
        child: _loading && _devices.isEmpty
            ? const Center(child: CircularProgressIndicator())
            : _error != null && _devices.isEmpty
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
                : _devices.isEmpty
                    ? ListView(
                        children: [
                          const SizedBox(height: 80),
                          Icon(Icons.computer_outlined,
                              size: 56, color: Colors.grey.shade400),
                          const SizedBox(height: 12),
                          const Text(
                            'Kurumunuza kayıtlı cihaz bulunamadı.\n'
                            'Bilgisayarda kurulum tamamlandığında burada listelenir.',
                            textAlign: TextAlign.center,
                            style: TextStyle(color: Color(0xFF64748B)),
                          ),
                        ],
                      )
                    : ListView.builder(
                        controller: _scrollCtrl,
                        padding: const EdgeInsets.all(12),
                        itemCount: _devices.length + 1,
                        itemBuilder: (ctx, i) {
                          if (i == _devices.length) {
                            return const Padding(
                              padding: EdgeInsets.only(top: 6, bottom: 10),
                              child: Text(
                                '↑ ↓ seç · Enter kilitle/kilidi aç · Delete sil',
                                textAlign: TextAlign.center,
                                style: TextStyle(
                                    color: Color(0xFF94A3B8), fontSize: 11),
                              ),
                            );
                          }
                          return KeyedSubtree(
                            key: _keys[i],
                            child: _DeviceCard(
                              device: _devices[i],
                              sending: _sending,
                              selected: i == _sel,
                              onToggle: () {
                                setState(() => _sel = i);
                                _toggleLock(_devices[i]);
                              },
                            ),
                          );
                        },
                      ),
      ),
    );
  }
}

class _DeviceCard extends StatelessWidget {
  const _DeviceCard({
    required this.device,
    required this.sending,
    required this.selected,
    required this.onToggle,
  });

  final Device device;
  final bool sending;
  final bool selected;
  final VoidCallback onToggle;

  @override
  Widget build(BuildContext context) {
    final d = device;
    final online = d.online();
    final isTeacher = d.role == 'teacher';
    final isSelf = d.id == ''; // rezerv

    return Card(
      margin: const EdgeInsets.only(bottom: 10),
      shape: RoundedRectangleBorder(
        borderRadius: BorderRadius.circular(14),
        side: selected
            ? const BorderSide(color: Color(0xFF2563EB), width: 2)
            : BorderSide.none,
      ),
      color: selected ? const Color(0xFFEFF6FF) : null,
      child: Padding(
        padding: const EdgeInsets.all(14),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                CircleAvatar(
                  backgroundColor: isTeacher
                      ? const Color(0xFF7C3AED)
                      : const Color(0xFF2563EB),
                  child: Text(isTeacher ? '👩‍🏫' : '💻',
                      style: const TextStyle(fontSize: 18)),
                ),
                const SizedBox(width: 12),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        d.name.isEmpty ? 'İsimsiz cihaz' : d.name,
                        style: const TextStyle(
                            fontWeight: FontWeight.bold, fontSize: 16),
                      ),
                      Text(
                        '${isTeacher ? 'Öğretmen' : 'Öğrenci'}'
                        '${d.appVersion.isNotEmpty ? ' · v${d.appVersion}' : ''}'
                        '${isSelf ? ' · bu cihaz' : ''}',
                        style: const TextStyle(
                            color: Color(0xFF64748B), fontSize: 12),
                      ),
                    ],
                  ),
                ),
                Container(
                  padding:
                      const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
                  decoration: BoxDecoration(
                    color: online
                        ? const Color(0xFFDCFCE7)
                        : const Color(0xFFF1F5F9),
                    borderRadius: BorderRadius.circular(20),
                  ),
                  child: Row(
                    mainAxisSize: MainAxisSize.min,
                    children: [
                      Icon(Icons.circle,
                          size: 8,
                          color: online
                              ? const Color(0xFF16A34A)
                              : const Color(0xFF94A3B8)),
                      const SizedBox(width: 5),
                      Text(
                        d.onlineText(),
                        style: TextStyle(
                          fontSize: 11,
                          fontWeight: FontWeight.w600,
                          color: online
                              ? const Color(0xFF16A34A)
                              : const Color(0xFF64748B),
                        ),
                      ),
                    ],
                  ),
                ),
              ],
            ),
            const SizedBox(height: 10),
            Wrap(
              spacing: 6,
              runSpacing: 6,
              children: [
                if (d.os.isNotEmpty) _chip(Icons.settings_suggest, d.os),
                if (d.ip.isNotEmpty) _chip(Icons.lan, d.ip),
                if (d.taskGuard) _chip(Icons.shield, 'Görev koruma'),
                if (d.locked)
                  _chip(Icons.lock, 'Kilitli', const Color(0xFFDC2626)),
              ],
            ),
            const SizedBox(height: 12),
            Row(
              children: [
                Expanded(
                  child: FilledButton.icon(
                    onPressed: sending ? null : onToggle,
                    style: FilledButton.styleFrom(
                      backgroundColor: d.locked
                          ? const Color(0xFF16A34A)
                          : const Color(0xFFDC2626),
                    ),
                    icon: Icon(d.locked ? Icons.lock_open : Icons.lock,
                        size: 18),
                    label: Text(d.locked ? 'Kilidi Aç' : 'Kilitle'),
                  ),
                ),
              ],
            ),
          ],
        ),
      ),
    );
  }

  Widget _chip(IconData icon, String text, [Color? color]) {
    final c = color ?? const Color(0xFF475569);
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
      decoration: BoxDecoration(
        color: const Color(0xFFF1F5F9),
        borderRadius: BorderRadius.circular(8),
      ),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: [
          Icon(icon, size: 13, color: c),
          const SizedBox(width: 4),
          Text(text,
              style: TextStyle(
                  fontSize: 11.5, color: c, fontWeight: FontWeight.w600)),
        ],
      ),
    );
  }
}
