import 'package:intl/date_symbol_data_local.dart';
import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'home_page.dart';
import 'login_page.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  await initializeDateFormatting('tr');
  runApp(const OptimusVeliApp());
}

class OptimusVeliApp extends StatelessWidget {
  const OptimusVeliApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'OptimusLock Veli',
      debugShowCheckedModeBanner: false,
      locale: const Locale('tr'),
      supportedLocales: const [Locale('tr'), Locale('en')],
      localizationsDelegates: GlobalMaterialLocalizations.delegates,
      theme: ThemeData(
        useMaterial3: true,
        colorScheme: ColorScheme.fromSeed(seedColor: const Color(0xFF2563EB)),
        scaffoldBackgroundColor: const Color(0xFFF1F5F9),
        appBarTheme: const AppBarTheme(
          backgroundColor: Color(0xFF0F172A),
          foregroundColor: Colors.white,
          elevation: 0,
        ),
        snackBarTheme: const SnackBarThemeData(behavior: SnackBarBehavior.floating),
      ),
      home: const Gate(),
    );
  }
}

/// Oturum kayıtlıysa ana ekran, değilse veli girişi gösterilir.
class Gate extends StatefulWidget {
  const Gate({super.key});

  @override
  State<Gate> createState() => _GateState();
}

class _GateState extends State<Gate> {
  AppCfg? _cfg;
  bool _checking = true;

  @override
  void initState() {
    super.initState();
    _load();
  }

  Future<void> _load() async {
    final c = await AppCfg.load();
    if (!mounted) return;
    setState(() {
      _cfg = c;
      _checking = false;
    });
  }

  Future<void> _logout() async {
    final c = _cfg;
    if (c == null) return;
    await c.clearSession();
    if (!mounted) return;
    setState(() {});
  }

  @override
  Widget build(BuildContext context) {
    final cfg = _cfg;
    if (cfg == null || _checking) {
      return const Scaffold(body: Center(child: CircularProgressIndicator()));
    }
    if (!cfg.isLoggedIn) {
      return LoginPage(
        cfg: cfg,
        onDone: (c) => setState(() => _cfg = c),
      );
    }
    return HomePage(cfg: cfg, onLogout: _logout);
  }
}
