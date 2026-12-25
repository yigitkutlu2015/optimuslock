import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'devices_page.dart';
import 'ders_programi_page.dart';
import 'scanner_page.dart';
import 'yoklama_page.dart';

/// Ana kabuk: alt menü ile Cihazlar / Yoklama / Ders Programı sayfaları.
/// Yalnızca etkin sekme ağaçta tutulur; böylece klavye olayları (ok tuşları,
/// Enter, Delete) doğrudan o sayfaya gider.
class Shell extends StatefulWidget {
  const Shell({
    super.key,
    required this.cfg,
    required this.onCfgChanged,
    required this.onLogout,
  });

  final AppCfg cfg;
  final ValueChanged<AppCfg> onCfgChanged;
  final VoidCallback onLogout;

  @override
  State<Shell> createState() => _ShellState();
}

class _ShellState extends State<Shell> {
  int _index = 0;

  Future<void> _rescan() async {
    final payload = await Navigator.of(context).push<Map<String, dynamic>>(
      MaterialPageRoute(builder: (_) => const ScannerPage()),
    );
    if (payload == null || !mounted) return;
    final c = widget.cfg;
    final url = (payload['url'] ?? '').toString();
    final key = (payload['key'] ?? '').toString();
    final kk = (payload['kk'] ?? '').toString();
    final ka = (payload['ka'] ?? '').toString();
    if (url.isNotEmpty) c.url = url;
    if (key.isNotEmpty) c.key = key;
    if (kk.isNotEmpty) c.kk = kk;
    if (ka.isNotEmpty) c.ka = ka;
    await c.save();
    widget.onCfgChanged(c);
    if (!mounted) return;
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(content: Text('✓ Bağlantı güncellendi — $kk')),
    );
  }

  Future<void> _logout() async {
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

  @override
  Widget build(BuildContext context) {
    final pages = [
      DevicesPage(cfg: widget.cfg),
      YoklamaPage(cfg: widget.cfg),
      DersProgramiPage(cfg: widget.cfg),
    ];
    return Scaffold(
      appBar: AppBar(
        title: Row(
          children: [
            const Icon(Icons.school, size: 22),
            const SizedBox(width: 8),
            Expanded(
              child: Text(
                widget.cfg.ka.isNotEmpty ? widget.cfg.ka : 'OptimusLock',
                overflow: TextOverflow.ellipsis,
              ),
            ),
          ],
        ),
        actions: [
          IconButton(
            tooltip: 'QR ile yeniden bağlan',
            icon: const Icon(Icons.qr_code_scanner),
            onPressed: _rescan,
          ),
          IconButton(
            tooltip: 'Çıkış (${widget.cfg.email})',
            icon: const Icon(Icons.logout),
            onPressed: _logout,
          ),
        ],
      ),
      body: pages[_index],
      bottomNavigationBar: NavigationBar(
        selectedIndex: _index,
        onDestinationSelected: (i) => setState(() => _index = i),
        destinations: const [
          NavigationDestination(
            icon: Icon(Icons.computer_outlined),
            selectedIcon: Icon(Icons.computer),
            label: 'Cihazlar',
          ),
          NavigationDestination(
            icon: Icon(Icons.fact_check_outlined),
            selectedIcon: Icon(Icons.fact_check),
            label: 'Yoklama',
          ),
          NavigationDestination(
            icon: Icon(Icons.calendar_month_outlined),
            selectedIcon: Icon(Icons.calendar_month),
            label: 'Ders Programı',
          ),
        ],
      ),
    );
  }
}
