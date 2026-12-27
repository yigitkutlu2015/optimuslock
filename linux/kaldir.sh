#!/usr/bin/env bash
# =============================================================
# OptimusLock - Pardus/Debian icin TAM kaldirma araci
#
# Kaldirilan her sey:
#   - optimuslock / optimuslock-yonetim / optimuslock-pano (.deb)
#   - AppImage dosyasi (ev dizini ve alti)
#   - ~/.config/OptimusLock (ayarlar: OptimusLock/Yonetim/Pano.conf)
#   - ~/.config/autostart/optimuslock.desktop (acilista baslatma)
#   - ~/.local/share/OptimusLock (gunlukler)
#   - Masaustu kisayolu ve ekran goruntuleri
#   - ~/Downloads/OptimusLock ve optimuslock-kurulum.json
#   - /etc/hosts icindeki "# BEGIN OptimusLock" engel blogu
#   - /etc/apt/sources.list.d/optimuslock.list (APT deposu kaydi)
#
# Parametreler:
#   --test (-t)   test modu: hicbir sey silmez, ne yapacagini yazar
#   --evet  (-y)  onay sormadan calisir
#   --yardim(-h)  bu yardimi gosterir
#
# Kullanim:
#   bash kaldir.sh            # onayli calisir
#   sudo bash kaldir.sh       # tum yetkilerle (onerilen)
#   bash kaldir.sh --test     # once ne olacagini gor
# =============================================================
set -u

TEST=0
EVET=0
for a in "$@"; do
    case "$a" in
        --test|-t) TEST=1 ;;
        --evet|-y|--yes) EVET=1 ;;
        --yardim|-h|--help)
            sed -n '2,30p' "$0" | sed 's/^# \{0,1\}//'
            exit 0 ;;
        *) echo "Bilinmeyen parametre: $a  (--yardim icin yardim)" >&2; exit 1 ;;
    esac
done

KIRMIZI='\033[0;31m'; YESIL='\033[0;32m'; SARI='\033[0;33m'; RENK='\033[0m'

echo "=============================================="
echo " OptimusLock tam kaldirma araci (Pardus)"
echo "=============================================="

if [ "$TEST" = 1 ]; then
    echo -e "${SARI}MOD: TEST - hicbir sey silinmeyecek.${RENK}"
fi

# ---------- bilgi: ne bulunuyor ----------
echo ""
echo "Sistemde bulunan OptimusLock izleri:"
BULUNAN=0
if dpkg -l 2>/dev/null | grep -qE '^ii  optimuslock'; then
    dpkg -l 2>/dev/null | grep -E '^ii  optimuslock' | awk '{print "  - paket: " $2 " " $3}'
    BULUNAN=1
else
    echo "  - paket: yok"
fi
APPIMAGE=""
while IFS= read -r f; do [ -n "$f" ] && APPIMAGE="$APPIMAGE$f
"; done <<EOF
$(find "$HOME" -maxdepth 3 -name 'OptimusLock*.AppImage' -type f 2>/dev/null)
EOF
if [ -n "$APPIMAGE" ]; then printf '%s' "$APPIMAGE" | sed 's/^/  - AppImage: /'; BULUNAN=1; fi
[ -d "$HOME/.config/OptimusLock" ]        && { echo "  - ayarlar: ~/.config/OptimusLock"; BULUNAN=1; }
[ -f "$HOME/.config/autostart/optimuslock.desktop" ] && { echo "  - acilista baslatma: ~/.config/autostart/optimuslock.desktop"; BULUNAN=1; }
[ -d "$HOME/.local/share/OptimusLock" ]   && { echo "  - gunlukler: ~/.local/share/OptimusLock"; BULUNAN=1; }
[ -f "$HOME/Desktop/OptimusLock.desktop" ] && { echo "  - masaustu kisayolu: ~/Desktop/OptimusLock.desktop"; BULUNAN=1; }
[ -d "$HOME/Downloads/OptimusLock" ]      && { echo "  - indirilen dosyalar: ~/Downloads/OptimusLock"; BULUNAN=1; }
grep -q 'BEGIN OptimusLock' /etc/hosts 2>/dev/null && { echo "  - hosts engel blogu: /etc/hosts"; BULUNAN=1; }
[ -f /etc/apt/sources.list.d/optimuslock.list ] && { echo "  - APT deposu: /etc/apt/sources.list.d/optimuslock.list"; BULUNAN=1; }
if [ "$BULUNAN" = 0 ]; then
    echo "  (bulunamadi - yine de kaldirma denenebilir)"
fi

# ---------- onay ----------
if [ "$TEST" = 0 ] && [ "$EVET" = 0 ]; then
    echo ""
    printf "Tum bu izler kaldirilsin mi? [e/H]: "
    read -r CEVAP || CEVAP=""
    if [ "$CEVAP" != "e" ] && [ "$CEVAP" != "E" ]; then
        echo "Iptal edildi."
        exit 0
    fi
fi

# ---------- yardimcilar ----------
kaldir() {
    # kaldir <aciklama> <komut...>
    local aciklama="$1"; shift
    if [ "$TEST" = 1 ]; then
        echo -e "[TEST] ${aciklama}"
    else
        if "$@"; then
            echo -e "${YESIL}OK${RENK}   $aciklama"
        else
            echo -e "${KIRMIZI}HATA${RENK} $aciklama"
        fi
    fi
}

SUDO=""
if [ "$(id -u)" != "0" ]; then
    if command -v sudo >/dev/null 2>&1; then SUDO="sudo"; else
        echo "Kok yetkisi gerekli ama sudo bulunamadi; 'sudo bash kaldir.sh' ile calistirin." >&2
        exit 1
    fi
fi

echo ""

# 1) calisan surecleri durdur
if [ "$TEST" = 1 ]; then
    echo "[TEST] Calisan surecler durdurulacak (OptimusLock*)"
else
    pkill -f 'OptimusLock' 2>/dev/null || true
    echo -e "${YESIL}OK${RENK}   Calisan surecler durduruldu"
    sleep 1
fi

# 2) .deb paketleri kaldir (purge: ayar dosyalari dahil)
PAKETLER=""
for p in optimuslock optimuslock-yonetim optimuslock-pano; do
    if dpkg -l "$p" 2>/dev/null | grep -q '^ii'; then PAKETLER="$PAKETLER $p"; fi
done
if [ -n "$PAKETLER" ]; then
    # shellcheck disable=SC2086
    kaldir "Paketler kaldiriliyor:$PAKETLER" $SUDO dpkg --purge $PAKETLER
else
    echo "- Kurulu optimuslock paketi yok"
fi

# 3) AppImage
if [ -n "$APPIMAGE" ]; then
    while IFS= read -r f; do
        [ -n "$f" ] && kaldir "AppImage siliniyor: $f" rm -f "$f"
    done <<EOF
$(printf '%s' "$APPIMAGE")
EOF
fi

# 4) kullanici ayarlari ve verileri
kaldir "Ayarlar siliniyor: ~/.config/OptimusLock"          rm -rf "$HOME/.config/OptimusLock"
kaldir "Acilista baslatma kaldiriliyor: optimuslock.desktop" rm -f "$HOME/.config/autostart/optimuslock.desktop"
kaldir "Gunlukler siliniyor: ~/.local/share/OptimusLock"   rm -rf "$HOME/.local/share/OptimusLock"
kaldir "Masaustu kisayolu siliniyor: OptimusLock.desktop"  rm -f "$HOME/Desktop/OptimusLock.desktop"
kaldir "Masaustu ekran goruntuleri siliniyor"              rm -f "$HOME/Desktop"/OptimusLock-Ekran-*.png
kaldir "Indirilen dosyalar siliniyor: ~/Downloads/OptimusLock" rm -rf "$HOME/Downloads/OptimusLock"
kaldir "Kurulum dosyasi siliniyor: optimuslock-kurulum.json" rm -f "$HOME/Downloads/optimuslock-kurulum.json"

# 5) hosts engel blogu
if grep -q 'BEGIN OptimusLock' /etc/hosts 2>/dev/null; then
    if [ "$TEST" = 1 ]; then
        echo "[TEST] /etc/hosts icinden OptimusLock engel blogu kaldirilacak"
    else
        TMPH="$(mktemp)"
        if sed '/^# BEGIN OptimusLock/,/^# END OptimusLock/d' /etc/hosts > "$TMPH"; then
            if $SUDO cp "$TMPH" /etc/hosts; then
                echo -e "${YESIL}OK${RENK}   /etc/hosts guncellendi (engel blogu kaldirildi)"
            else
                echo -e "${KIRMIZI}HATA${RENK} /etc/hosts yazilamadi"
            fi
        else
            echo -e "${KIRMIZI}HATA${RENK} hosts islenemedi"
        fi
        rm -f "$TMPH"
        if command -v resolvectl >/dev/null 2>&1; then
            $SUDO resolvectl flush-caches 2>/dev/null || true
        fi
    fi
else
    echo "- /etc/hosts icinde OptimusLock blogu yok"
fi

# 6) APT deposu kaydi
if [ -f /etc/apt/sources.list.d/optimuslock.list ]; then
    kaldir "APT deposu kaydi siliniyor: optimuslock.list" \
        rm -f /etc/apt/sources.list.d/optimuslock.list
fi

# 7) son kontrol
echo ""
echo "=============================================="
if [ "$TEST" = 1 ]; then
    echo -e "${SARI}TEST tamamlandi - hicbir sey silinmedi.${RENK}"
    echo "Gercek icin: sudo bash kaldir.sh"
else
    KALAN=0
    dpkg -l 2>/dev/null | grep -qE '^ii  optimuslock' && KALAN=1
    [ -d "$HOME/.config/OptimusLock" ] && KALAN=1
    [ -f "$HOME/.config/autostart/optimuslock.desktop" ] && KALAN=1
    [ -d "$HOME/.local/share/OptimusLock" ] && KALAN=1
    grep -q 'BEGIN OptimusLock' /etc/hosts 2>/dev/null && KALAN=1
    if [ "$KALAN" = 0 ]; then
        echo -e "${YESIL}OptimusLock tamamen kaldirildi.${RENK}"
    else
        echo -e "${KIRMIZI}Bazi izler kaldi - yukaridaki HATA satirlarina bakin.${RENK}"
        exit 1
    fi
fi
echo "=============================================="
