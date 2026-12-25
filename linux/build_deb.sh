#!/usr/bin/env bash
# OptimusLock — Debian/Pardus için .deb paketi (kendinden bağımlı / "fat")
#
# Qt kütüphaneleri ve tüm çalışma zamanı bağımlılıkları paketin içine
# kopyalanır; hedef sistemde Qt6 kurulu olmak ZORUNDA DEĞİLDİR. Paket adı
# farkları (t64 vb.) ve Qt sürüm uyuşmazlıkları bu şekilde önlenir.
#
# Kullanım:
#   linux/build_deb.sh
#
# Ortam değişkenleri:
#   OL_BUILD_DIR   Derleme dizini (varsayılan: build-linux)
#
# Çıktı: dist/optimuslock_<sürüm>_<mimarî>.deb
#
# NOT: glibc (libc6) paketlenmez — sistemden gelir. En taşınabilir paketi,
# hedefe yakın/eski glibc'li bir ortamda derlenerek alınır (örn. Debian 12
# chroot). Debian 12+ (Pardus 23, Ubuntu 22.04+) hedeflenir.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${OL_BUILD_DIR:-$ROOT/build-linux}"
DIST="$ROOT/dist"

# ------------------------------------------------------------------ araçlar
need() {
    command -v "$1" >/dev/null 2>&1 || {
        echo "HATA: '$1' bulunamadı. Gereksinimler:" >&2
        echo "  sudo apt install build-essential cmake ninja-build qt6-base-dev \\
        qt6-base-dev-tools libx11-dev libgl1-mesa-dev" >&2
        exit 1
    }
}
need cmake
need ninja
need dpkg-deb
need dpkg
need ldd

# Qt kök dizini: sistem Qt6 veya elle derlenmiş /opt/Qt-*
QT_ROOT=""
if pkg-config --exists Qt6Widgets 2>/dev/null; then
    :   # sistem Qt'si — CMAKE_PREFIX_PATH gerekmez
elif [ -e /usr/lib/"$(uname -m)"-linux-gnu/cmake/Qt6/Qt6Config.cmake ] \
   || [ -e /usr/lib/cmake/Qt6/Qt6Config.cmake ]; then
    :   # cmake üzerinden bulunan sistem Qt'si
else
    for d in /opt/Qt-*/lib/cmake/Qt6; do
        if [ -e "$d/Qt6Config.cmake" ]; then
            QT_ROOT="${d%/lib/cmake/Qt6}"
            break
        fi
    done
    if [ -z "$QT_ROOT" ]; then
        echo "HATA: Qt6 geliştirme dosyaları bulunamadı." >&2
        echo "  sudo apt install qt6-base-dev   (veya /opt/Qt-* altına Qt kurun)" >&2
        exit 1
    fi
    echo "==> Qt kök dizini: $QT_ROOT"
fi

# Elle kurulmuş Qt için ldd'nin kütüphaneleri bulabilmesi
# (yoksa paketleme sırasında libQt6* kopyalanmaz)
if [ -n "$QT_ROOT" ]; then
    export LD_LIBRARY_PATH="$QT_ROOT/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi

VERSION="$(sed -n 's/^project(OptimusLock VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
[ -n "$VERSION" ] || VERSION="1.0.0"
ARCH="$(dpkg --print-architecture)"
PKG="optimuslock"
OUT="$DIST/${PKG}_${VERSION}_${ARCH}.deb"
APPDIR_NAME="OptimusLock"

echo "==> OptimusLock $VERSION — .deb (kendinden bağımlı) — $ARCH"

# ------------------------------------------------------------------ derleme
if [ ! -f "$BUILD/build.ninja" ]; then
    echo "==> CMake yapılandırması ($BUILD)"
    CMAKE_ARGS=()
    [ -n "$QT_ROOT" ] && CMAKE_ARGS+=(-DCMAKE_PREFIX_PATH="$QT_ROOT")
    cmake -S "$ROOT" -B "$BUILD" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX=/usr \
        "${CMAKE_ARGS[@]}"
fi
echo "==> Derleme"
cmake --build "$BUILD" --parallel

BIN="$BUILD/OptimusLock"
[ -x "$BIN" ] || { echo "HATA: $BIN derlenemedi." >&2; exit 1; }

# ------------------------------------------------------------------ staging
echo "==> Paket ağacı hazırlanıyor"
STAGE="$BUILD/debroot"
LIBDIR="usr/lib/$APPDIR_NAME"
rm -rf "$STAGE"

install -D -m755 "$BIN" "$STAGE/$LIBDIR/OptimusLock"
mkdir -p "$STAGE/$LIBDIR/lib" "$STAGE/$LIBDIR/plugins" "$STAGE/usr/bin"

# Açtırıcı betik: kütüphane/eklenti yollarını paket içine yönlendirir
cat > "$STAGE/usr/bin/OptimusLock" <<'EOF'
#!/bin/sh
# OptimusLock açtırıcı — paket içi Qt kütüphanelerini kullanır.
HERE=/usr/lib/OptimusLock
export LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="$HERE/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="$HERE/plugins/platforms"
exec "$HERE/OptimusLock" "$@"
EOF
chmod 755 "$STAGE/usr/bin/OptimusLock"

# --- Qt eklentileri (platform, tls, imageformats, xcbglintegrations ...)
QT_PLUGINS_SRC=""
for p in \
    ${QT_ROOT:+"$QT_ROOT/plugins"} \
    /usr/lib/"$(uname -m)"-linux-gnu/qt6/plugins \
    /usr/lib/qt6/plugins \
    "$(dirname "$(command -v qmake6 || echo /usr/lib/qt6/bin)")/../plugins"; do
    if [ -d "$p/platforms" ]; then QT_PLUGINS_SRC="$p"; break; fi
done
if [ -z "$QT_PLUGINS_SRC" ]; then
    echo "HATA: Qt6 eklenti dizini bulunamadı (platforms/)." >&2
    exit 1
fi
echo "==> Qt eklentileri: $QT_PLUGINS_SRC"

EXCLUDE_PLUGIN_DIRS='^(sqldrivers|qml|scenegraph|waylandcompositor|renderers|glcontexts)$'
for d in "$QT_PLUGINS_SRC"/*; do
    name="$(basename "$d")"
    echo "$name" | grep -Eq "$EXCLUDE_PLUGIN_DIRS" && continue
    cp -r "$d" "$STAGE/$LIBDIR/plugins/"
done

# --- Masaüstü girişi, ikon, belgeler
install -D -m644 "$ROOT/linux/OptimusLock.desktop" \
    "$STAGE/usr/share/applications/OptimusLock.desktop"
install -D -m644 "$ROOT/linux/optimuslock.metainfo.xml" \
    "$STAGE/usr/share/metainfo/optimuslock.metainfo.xml"
install -D -m644 "$ROOT/resources/optimuslock.png" \
    "$STAGE/usr/share/icons/hicolor/256x256/apps/OptimusLock.png"
install -D -m644 "$ROOT/README.md" "$STAGE/usr/share/doc/$APPDIR_NAME/README.md"
cat > "$STAGE/usr/share/doc/$APPDIR_NAME/copyright" <<'EOF'
Format: https://www.debian.org/doc/packaging-manuals/copyright-format/1.0/
Upstream-Name: OptimusLock
Comment: Kurum içi kullanım için geliştirilmiştir (bkz. README.md).

Files: *
Copyright: 2026 OptimusLock Projesi
License: kurum-ici-kullanim
 Bu yazılım kurum içi kullanım için geliştirilmiştir.
 İzinsiz dağıtım ve ticari kullanım için proje sahibinden
 onay alınmalıdır.
EOF
chmod 644 "$STAGE/usr/share/doc/$APPDIR_NAME/copyright"
chmod 644 "$STAGE/usr/share/doc/$APPDIR_NAME/README.md"

# ------------------------------------- çalışma zamanı kütüphaneleri (paketi iç)
# Sistem çekirdek kitaplıkları ve sürücü kitaplıkları paketlenmez.
EXCLUDE='(linux-vdso|ld-linux|libc\.so|libm\.so|libpthread|libdl\.so|librt\.so|libresolv|libutil\.so|libgcc_s|libGL\.so|libEGL|libGLX|libGLES|libdrm|libgbm|libxcb-shm|libX11-xcb)'

copy_deps() {
    local elf="$1" lib base
    local tmpfile="$STAGE/.ldd.$$"
    ldd "$elf" 2>/dev/null | awk '/=>/ {print $3} /^\// {print $1}' > "$tmpfile" || true
    while read -r lib; do
        [ -n "$lib" ] && [ -f "$lib" ] || continue
        if echo "$lib" | grep -Eq "$EXCLUDE"; then
            continue
        fi
        base="$(basename "$lib")"
        if [ ! -e "$STAGE/$LIBDIR/lib/$base" ]; then
            cp -L "$lib" "$STAGE/$LIBDIR/lib/"
        fi
    done < "$tmpfile"
    rm -f "$tmpfile"
    return 0
}

echo "==> Bağımlı kütüphaneler kopyalanıyor (ldd)"
# Önce uygulama, sonra tüm eklentiler (üç tur: dolaylı bağımlılıklar için)
TMP_SO="$STAGE/.solist.$$"
for _pass in 1 2 3; do
    copy_deps "$STAGE/$LIBDIR/OptimusLock"
    find "$STAGE/$LIBDIR/lib" "$STAGE/$LIBDIR/plugins" -name '*.so*' -type f > "$TMP_SO"
    while IFS= read -r so; do
        copy_deps "$so"
    done < "$TMP_SO"
done
rm -f "$TMP_SO"

# ------------------------------------- OpenSSL 1.1 (Qt TLS eklentisi için)
# Qt 6.2.4'ün tls eklentisi OpenSSL 1.x ile derlenmiştir ve libssl.so.1.1'i
# dlopen(3) ile arar — bu nedenle ldd listesine düşmez, elle paketlenir.
# Pardus 23+/Debian 13+ üzerinde yalnızca OpenSSL 3 bulunduğundan, sürüm
# kontrolü ("built with 1.x, runtime >= 3.x") reddeder ve "TLS initialization
# failed" oluşur. Paket içindeki libssl.so.1.1, açtırıcı betiğin
# LD_LIBRARY_PATH ile ilk aradığı yerde olduğu için sistemdeki so.3'ü ezer.
TLS_PLUGIN=""
for p in "$STAGE/$LIBDIR/plugins/tls"/*.so; do
    [ -f "$p" ] || continue
    if grep -qa 'built with OpenSSL 1.x' "$p"; then TLS_PLUGIN="$p"; break; fi
done
if [ -n "$TLS_PLUGIN" ]; then
    echo "==> TLS eklentisi OpenSSL 1.1 gerektiriyor — kütüphaneler paketleniyor"
    SSL_SRC=""
    for d in ${OL_OPENSSL11_DIR:+"$OL_OPENSSL11_DIR"} \
             /usr/lib/"$(uname -m)"-linux-gnu \
             /usr/lib64 /lib/"$(uname -m)"-linux-gnu /usr/local/lib; do
        [ -n "$d" ] && [ -f "$d/libssl.so.1.1" ] && [ -f "$d/libcrypto.so.1.1" ] && SSL_SRC="$d" && break
    done
    if [ -z "$SSL_SRC" ]; then
        echo "HATA: libssl.so.1.1 / libcrypto.so.1.1 bulunamadı." >&2
        echo "  Qt TLS eklentisi OpenSSL 1.1 gerektirir; hedef sistemde (Pardus 23+)" >&2
        echo "  bulunmadığından paketin içine alınmalıdır." >&2
        echo "  libssl1.1 paketini kurun veya OL_OPENSSL11_DIR=<dizin> ile yol gösterin." >&2
        exit 1
    fi
    cp -L "$SSL_SRC/libssl.so.1.1" "$SSL_SRC/libcrypto.so.1.1" "$STAGE/$LIBDIR/lib/"
    echo "    kaynak: $SSL_SRC/libssl.so.1.1, libcrypto.so.1.1"
else
    echo "==> TLS eklentisi OpenSSL 1.x gerektirmiyor — paketleme atlanıyor"
fi

# ------------------------------------------- sistem bağımlılıkları (Depends)
echo "==> Sistem bağımlılıkları hesaplanıyor"
declare -A SEEN=()
DEPS=()
add_dep() {
    local p="$1" name="${1%% *}"   # 'libc6 (>= 2.36)' -> 'libc6'
    [ -n "$p" ] || return 0
    [ -z "${SEEN[$name]:-}" ] || return 0
    SEEN[$name]=1
    DEPS+=("$p")
}

# glibc sürüm zorunluluğu — önce ekle ki tarama düz 'libc6' eklemesin
GLIBC_VER="$(ldd --version 2>/dev/null | head -n1 | grep -oE '[0-9]+\.[0-9]+$' || true)"
if [ -n "$GLIBC_VER" ]; then
    add_dep "libc6 (>= $GLIBC_VER)"
fi

# Paketlenmeyen (EXCLUDE) kütüphaneler sistemden gelmelidir:
# uygulama + paket içindeki TÜM ELF dosyaları üzerinden tara.
TMP_ALL="$STAGE/.alldeps.$$"
{
    ldd "$STAGE/$LIBDIR/OptimusLock" 2>/dev/null
    find "$STAGE/$LIBDIR/lib" "$STAGE/$LIBDIR/plugins" -name '*.so*' -type f \
         -exec ldd {} \; 2>/dev/null
} | awk '/=>/ {print $3} /^\// {print $1}' | sort -u > "$TMP_ALL"

while IFS= read -r path; do
    [ -n "$path" ] && [ -e "$path" ] || continue
    base="$(basename "$path")"
    echo "$base" | grep -Eq "$EXCLUDE" || continue
    line="$(dpkg -S -- "$path" 2>/dev/null | head -n1 || true)"
    [ -n "$line" ] || continue
    pkg="${line%%:*}"
    # libgcc_s.so.1: Debian 10 paket adı 'libgcc1', Debian 11+ (Pardus 21/23)
    # 'libgcc-s1'. Hedef sistemde karşılığı olmayan tek ad yazılırsa kurulum
    # "unmet dependencies" ile düşer — alternatif bağımlılık her ikisini kapsar.
    case "$pkg" in
        libgcc1|libgcc-s1) pkg="libgcc-s1 | libgcc1" ;;
    esac
    add_dep "$pkg"
done < "$TMP_ALL"
rm -f "$TMP_ALL"

if [ "${#DEPS[@]}" -eq 0 ]; then
    echo "HATA: hiç sistem bağımlılığı bulunamadı." >&2
    exit 1
fi
DEPSTR="$(printf '%s, ' "${DEPS[@]}")"
DEPSTR="${DEPSTR%, }"
echo "  Depends: $DEPSTR"
BUNDLED="$(find "$STAGE/$LIBDIR/lib" -name '*.so*' | wc -l)"
echo "  Paket içi kütüphane: $BUNDLED · Eklenti dizini: $(ls "$STAGE/$LIBDIR/plugins" | wc -l)"

# ------------------------------------------------------------------ control
mkdir -p "$STAGE/DEBIAN"
SIZE_KB="$(du -sk "$STAGE" | cut -f1)"
cat > "$STAGE/DEBIAN/control" <<EOF
Package: $PKG
Version: $VERSION
Section: education
Priority: optional
Architecture: $ARCH
Maintainer: cykdigital <cykdigital@outlook.com.tr>
Homepage: https://optimuslock.netlify.app/
Installed-Size: $SIZE_KB
Depends: $DEPSTR
Description: BT sınıfı bilgisayar izleme ve yönetim aracı
 OptimusLock, BT sınıfları için bilgisayar izleme, uzaktan ekran kilidi,
 web/uygulama/görev yöneticisi engelleme, dosya paylaşımı ve canlı ekran
 izleme sunar. Sınıf bilgisayarları Supabase üzerinden öğretmen paneliyle
 yönetilir.
 .
 Qt kütüphaneleri paketin içindedir; hedef sistemde Qt6 kurulu olması
 gerekmez. İlk açılışta kurulum sihirbazı açılır; öğretmen masaüstü
 kısayolu, öğrenci ise yalnızca tepsi simgesi kullanır.
EOF
chmod 644 "$STAGE/DEBIAN/control"
chmod 755 "$STAGE/DEBIAN"

# ------------------------------------------------------------------ paketle
echo "==> Paket oluşturuluyor"
mkdir -p "$DIST"
rm -f "$OUT"
dpkg-deb --build --root-owner-group -Zxz "$STAGE" "$OUT" >/dev/null

echo
echo "OK: $OUT ($(du -h "$OUT" | cut -f1))"
dpkg-deb -I "$OUT" | sed -n '1,18p'
echo
echo "Kurulum:    sudo apt install \"$OUT\""
echo "Kaldırma:   sudo apt remove $PKG"
echo
