import 'package:intl/date_symbol_data_local.dart';
import 'package:material_ui/material_ui.dart';

import 'config.dart';
import 'login_page.dart';
import 'sb.dart';
import 'setup_page.dart';
import 'shell.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  await initializeDateFormatting('tr');
  runApp(const OptimusApp());
}

class OptimusApp extends StatelessWidget {
  const OptimusApp({super.key});

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'OptimusLock Mobil',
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

/// Oturum yoksa giriş sayfası, kurulum tamamlanmamışsa kurulum sayfası,
/// aksi halde ana kabuğu gösterir.
class Gate extends StatefulWidget {
  const Gate({super.key});

  @override
  State<Gate> createState() => _GateState();
}

class _GateState extends State<Gate> {
  AppCfg? _cfg;
  bool _authed = false;
  bool _checking = true;

  Future<void> _load() async {
    final c = await AppCfg.load();
    var authed = false;
    if (c.accessToken.isNotEmpty) {
      Sb.bearerToken = c.accessToken;
      try {
        if (await Sb.validSession(c.url, c.key, c.accessToken)) {
          authed = true;
        } else if (c.refreshToken.isNotEmpty) {
          // Jeton süresi dolmuş olabilir — yenilemeyi dene
          try {
            final s = await Sb.refreshSession(
                c.url, c.key, c.refreshToken);
            c.accessToken = (s['access_token'] ?? '').toString();
            c.refreshToken =
                (s['refresh_token'] ?? c.refreshToken).toString();
            await c.save();
            Sb.bearerToken = c.accessToken;
            authed = c.accessToken.isNotEmpty;
          } catch (_) {
            authed = false;
          }
        }
        if (!authed) {
          await c.clearSession();
          Sb.bearerToken = null;
        }
      } catch (_) {
        // Ağ hatası: kayıtlı oturumla çevrimdışı devam et
        authed = true;
      }
    }
    if (mounted) {
      setState(() {
        _cfg = c;
        _authed = authed;
        _checking = false;
      });
    }
  }

  Future<void> _logout(AppCfg c) async {
    await c.clearSession();
    Sb.bearerToken = null;
    if (mounted) setState(() => _authed = false);
  }

  @override
  void initState() {
    super.initState();
    _load();
  }

  @override
  Widget build(BuildContext context) {
    final cfg = _cfg;
    if (cfg == null || _checking) {
      return const Scaffold(body: Center(child: CircularProgressIndicator()));
    }
    if (!_authed) {
      return LoginPage(
        cfg: cfg,
        onDone: (c) => setState(() {
          _cfg = c;
          _authed = true;
        }),
      );
    }
    if (!cfg.isSetup) {
      return SetupPage(
        cfg: cfg,
        onDone: (c) => setState(() => _cfg = c),
      );
    }
    return Shell(
      cfg: cfg,
      onCfgChanged: (c) => setState(() => _cfg = c),
      onLogout: () => _logout(cfg),
    );
  }
}
