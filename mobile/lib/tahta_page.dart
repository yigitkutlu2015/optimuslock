import 'dart:async';
import 'dart:convert';

import 'package:flutter/services.dart';
import 'package:intl/intl.dart';
import 'package:material_ui/material_ui.dart';
import 'package:qr_flutter/qr_flutter.dart';

import 'config.dart';
import 'sb.dart';

/// Akıllı tahta paneli: saat/tarih, yeni cihaz QR'ı ve duyurular.
class TahtaPage extends StatefulWidget {
  const TahtaPage({super.key, required this.cfg});

  final AppCfg cfg;

  @override
  State<TahtaPage> createState() => _TahtaPageState();
}

class _TahtaPageState extends State<TahtaPage> {
  DateTime _now = DateTime.now();
  List<Duyuru> _anns = [];
  Timer? _clock;
  Timer? _annTimer;
  bool _immersive = false;

  String get _payload => jsonEncode({
        't': 'ol-enroll',
        'v': 1,
        'url': widget.cfg.url,
        'key': widget.cfg.key,
        'kk': widget.cfg.kk,
        'ka': widget.cfg.ka,
        // 'did' yok: kayıt kimliğini tarayan telefon üretir
      });

  @override
  void initState() {
    super.initState();
    _clock = Timer.periodic(const Duration(seconds: 1), (_) {
      if (mounted) setState(() => _now = DateTime.now());
    });
    _loadAnns();
    _annTimer = Timer.periodic(
        const Duration(seconds: 10), (_) => _loadAnns(silent: true));
  }

  @override
  void dispose() {
    _clock?.cancel();
    _annTimer?.cancel();
    SystemChrome.setEnabledSystemUIMode(SystemUiMode.edgeToEdge);
    super.dispose();
  }

  Future<void> _loadAnns({bool silent = false}) async {
    try {
      final sb = Sb(widget.cfg.url, widget.cfg.key);
      final rows = await sb.get(
          'duyurular?select=id,baslik,icerik,created_at'
          '&kurum_kodu=eq.${Uri.encodeComponent(widget.cfg.kk)}'
          '&order=created_at.desc&limit=30');
      if (!mounted) return;
      setState(() {
        _anns = (rows as List)
            .map((e) => Duyuru.fromJson(Map<String, dynamic>.from(e)))
            .toList();
      });
    } catch (_) {
      // sessizce yoksay (bağlantı yoksa saat yine çalışır)
    }
  }

  Future<void> _toggleImmersive() async {
    _immersive = !_immersive;
    await SystemChrome.setEnabledSystemUIMode(_immersive
        ? SystemUiMode.immersiveSticky
        : SystemUiMode.edgeToEdge);
    if (mounted) setState(() {});
  }

  /// Klavye: Enter / Boşluk tam ekranı açıp kapatır.
  KeyEventResult _onKey(FocusNode node, KeyEvent e) {
    if (e is! KeyDownEvent) return KeyEventResult.ignored;
    final k = e.logicalKey;
    if (k == LogicalKeyboardKey.enter ||
        k == LogicalKeyboardKey.numpadEnter ||
        k == LogicalKeyboardKey.space) {
      _toggleImmersive();
      return KeyEventResult.handled;
    }
    return KeyEventResult.ignored;
  }

  String get _time => DateFormat('HH:mm').format(_now);
  String get _seconds => DateFormat('ss').format(_now);
  String get _date => DateFormat('d MMMM yyyy EEEE', 'tr').format(_now);

  @override
  Widget build(BuildContext context) {
    final dark = const Color(0xFF0F172A);
    return Focus(
      autofocus: true,
      onKeyEvent: _onKey,
      child: Container(
      color: dark,
      child: SafeArea(
        child: Column(
          children: [
            // Üst: başlık + tam ekran
            Padding(
              padding: const EdgeInsets.fromLTRB(16, 12, 8, 0),
              child: Row(
                children: [
                  const Icon(Icons.school, color: Color(0xFF93C5FD), size: 20),
                  const SizedBox(width: 8),
                  Expanded(
                    child: Text(
                      'OptimusLock Akıllı Tahta'
                      '${widget.cfg.ka.isNotEmpty ? ' — ${widget.cfg.ka}' : ''}',
                      style: const TextStyle(
                        color: Color(0xFF93C5FD),
                        fontWeight: FontWeight.bold,
                        fontSize: 15,
                      ),
                      overflow: TextOverflow.ellipsis,
                    ),
                  ),
                  IconButton(
                    tooltip: _immersive ? 'Çık' : 'Tam ekran',
                    icon: Icon(
                      _immersive ? Icons.fullscreen_exit : Icons.fullscreen,
                      color: const Color(0xFF94A3B8),
                    ),
                    onPressed: _toggleImmersive,
                  ),
                ],
              ),
            ),
            Expanded(
              child: SingleChildScrollView(
                padding: const EdgeInsets.fromLTRB(16, 8, 16, 16),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    // Saat + QR
                    Row(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Expanded(
                          child: Column(
                            crossAxisAlignment: CrossAxisAlignment.start,
                            children: [
                              FittedBox(
                                fit: BoxFit.scaleDown,
                                child: Text(
                                  _time,
                                  style: const TextStyle(
                                    color: Color(0xFFF8FAFC),
                                    fontSize: 88,
                                    fontWeight: FontWeight.bold,
                                    height: 1,
                                    letterSpacing: -3,
                                  ),
                                ),
                              ),
                              const SizedBox(height: 6),
                              Text(
                                '$_date  •  $_seconds sn',
                                style: const TextStyle(
                                  color: Color(0xFFCBD5E1),
                                  fontSize: 17,
                                ),
                              ),
                            ],
                          ),
                        ),
                        const SizedBox(width: 12),
                        Column(
                          children: [
                            Container(
                              padding: const EdgeInsets.all(10),
                              decoration: BoxDecoration(
                                color: Colors.white,
                                borderRadius: BorderRadius.circular(14),
                              ),
                              child: QrImageView(
                                data: _payload,
                                size: 132,
                                backgroundColor: Colors.white,
                                errorCorrectionLevel: QrErrorCorrectLevel.M,
                              ),
                            ),
                            const SizedBox(height: 6),
                            const SizedBox(
                              width: 150,
                              child: Text(
                                'Yeni cihaz için OptimusLock Mobil ile QR’ı tarayın',
                                textAlign: TextAlign.center,
                                style: TextStyle(
                                    color: Color(0xFF94A3B8), fontSize: 11),
                              ),
                            ),
                          ],
                        ),
                      ],
                    ),
                    const SizedBox(height: 18),
                    const Divider(color: Color(0xFF1E293B)),
                    const SizedBox(height: 8),
                    const Row(
                      children: [
                        Icon(Icons.campaign, color: Color(0xFFFDE68A), size: 20),
                        SizedBox(width: 8),
                        Text(
                          'Duyurular',
                          style: TextStyle(
                            color: Color(0xFFFDE68A),
                            fontSize: 18,
                            fontWeight: FontWeight.bold,
                          ),
                        ),
                      ],
                    ),
                    const SizedBox(height: 10),
                    if (_anns.isEmpty)
                      const Padding(
                        padding: EdgeInsets.symmetric(vertical: 18),
                        child: Text(
                          'Henüz duyuru yok.',
                          textAlign: TextAlign.center,
                          style: TextStyle(color: Color(0xFF64748B)),
                        ),
                      )
                    else
                      ..._anns.map(_annCard),
                  ],
                ),
              ),
            ),
          ],
        ),
      ),
      ),
    );
  }

  Widget _annCard(Duyuru d) {
    return Container(
      margin: const EdgeInsets.only(bottom: 10),
      padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 12),
      decoration: BoxDecoration(
        color: const Color(0xFF1E293B),
        borderRadius: BorderRadius.circular(12),
      ),
      child: Column(
        crossAxisAlignment: CrossAxisAlignment.start,
        children: [
          Text(
            d.baslik,
            style: const TextStyle(
              color: Color(0xFFFDE68A),
              fontSize: 17,
              fontWeight: FontWeight.bold,
            ),
          ),
          if (d.icerik.isNotEmpty) ...[
            const SizedBox(height: 4),
            Text(
              d.icerik,
              style: const TextStyle(color: Color(0xFFE2E8F0), fontSize: 15),
            ),
          ],
          if (d.createdAt != null) ...[
            const SizedBox(height: 6),
            Text(
              DateFormat('dd.MM.yyyy  HH:mm').format(d.createdAt!),
              style: const TextStyle(color: Color(0xFF64748B), fontSize: 11),
            ),
          ],
        ],
      ),
    );
  }
}
