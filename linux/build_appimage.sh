#!/usr/bin/env bash
# OptimusLock — Pardus (Debian tabanlı) için AppImage üretim betiği
#
# Kullanım:
#   linux/build_appimage.sh
#
# Gereksinimler (Pardus/Debian):
#   sudo apt install build-essential cmake ninja-build \
#        qt6-base-dev qt6-base-dev-tools libx11-dev libgl1-mesa-dev \
#        curl file desktop-file-utils
#
# Çıktı: dist/OptimusLock-<sürüm>-x86_64.AppImage
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="$ROOT/build-linux"
APPDIR="$ROOT/build-linux/OptimusLock.AppDir"
DIST="$ROOT/dist"
ARCH="x86_64"
APPIMAGE_TOOL="$ROOT/linux/tools/appimagetool-$ARCH.AppImage"

# ------------------------------------------------------------------ araçlar
need() {
    command -v "$1" >/dev/null 2>&1 || {
        echo "HATA: '$1' bulunamadı. Gereksinimler:" >&2
        echo "  sudo apt install build-essential cmake ninja-build qt6-base-dev \\
        qt6-base-dev-tools libx11-dev libgl1-mesa-dev curl file desktop-file-utils" >&2
        exit 1
    }
}
need cmake
need ninja
need curl
need ldd
need file

if ! pkg-config --exists Qt6Widgets 2>/dev/null; then
    # pkg-config yoksa cmake üzerinden denenecek; yine de net hata ver
    if [ ! -e /usr/lib/"$(uname -m)"-linux-gnu/cmake/Qt6/Qt6Config.cmake ] \
       && [ ! -e /usr/lib/cmake/Qt6/Qt6Config.cmake ]; then
        # Elle derlenmiş Qt (/opt/Qt-*) var mı? (Pardus WSL: /opt/Qt-6.2.4)
        if ! ls /opt/Qt-*/lib/cmake/Qt6/Qt6Config.cmake >/dev/null 2>&1; then
            echo "HATA: Qt6 geliştirme dosyaları bulunamadı." >&2
            echo "  sudo apt install qt6-base-dev   (veya /opt/Qt-* altına Qt kurun)" >&2
            exit 1
        fi
    fi
fi

# Qt kök dizini: sistem Qt6 yoksa elle derlenmiş /opt/Qt-*
QT_ROOT=""
if ! ls /usr/lib/"$(uname -m)"-linux-gnu/cmake/Qt6/Qt6Config.cmake >/dev/null 2>&1 \
   && ! ls /usr/lib/cmake/Qt6/Qt6Config.cmake >/dev/null 2>&1; then
    for d in /opt/Qt-*/lib/cmake/Qt6; do
        if [ -e "$d/Qt6Config.cmake" ]; then
            QT_ROOT="${d%/lib/cmake/Qt6}"
            break
        fi
    done
fi
if [ -n "$QT_ROOT" ]; then
    echo "==> Qt kök dizini: $QT_ROOT"
    export LD_LIBRARY_PATH="$QT_ROOT/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi

VERSION="$(sed -n 's/^project(OptimusLock VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
[ -n "$VERSION" ] || VERSION="1.0.0"
echo "==> OptimusLock $VERSION — AppImage derleniyor"

# ------------------------------------------------------------------ derleme
echo "==> CMake yapılandırması"
CMAKE_ARGS=(-S "$ROOT" -B "$BUILD" -G Ninja
    -DCMAKE_BUILD_TYPE=Release
    -DCMAKE_INSTALL_PREFIX=/usr)
[ -n "$QT_ROOT" ] && CMAKE_ARGS+=(-DCMAKE_PREFIX_PATH="$QT_ROOT")
cmake "${CMAKE_ARGS[@]}"
echo "==> Derleme"
cmake --build "$BUILD" --parallel

BIN="$BUILD/OptimusLock"
[ -x "$BIN" ] || { echo "HATA: $BIN derlenemedi." >&2; exit 1; }

# --------------------------------------------------------------- AppDir
echo "==> AppDir oluşturuluyor"
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/lib" \
         "$APPDIR/usr/plugins" "$APPDIR/usr/share/applications" \
         "$APPDIR/usr/share/icons/hicolor/256x256/apps" \
         "$APPDIR/usr/share/metainfo" "$DIST"

cp "$BIN" "$APPDIR/usr/bin/OptimusLock"
cp "$ROOT/linux/AppRun" "$APPDIR/AppRun"
chmod +x "$APPDIR/AppRun"
cp "$ROOT/linux/OptimusLock.desktop" "$APPDIR/OptimusLock.desktop"
cp "$ROOT/linux/OptimusLock.desktop" "$APPDIR/usr/share/applications/"
cp "$ROOT/resources/optimuslock.png" "$APPDIR/OptimusLock.png"
cp "$ROOT/resources/optimuslock.png" \
   "$APPDIR/usr/share/icons/hicolor/256x256/apps/OptimusLock.png"
ln -sf OptimusLock.png "$APPDIR/.DirIcon"

# -------------------------------------------------- Qt kütüphaneleri/eklentileri
QT_BIN_DIR="$(dirname "$(command -v qmake6 || command -v qmake || true)")"
if [ -z "$QT_BIN_DIR" ] || [ "$QT_BIN_DIR" = "/bin" ] || [ "$QT_BIN_DIR" = "/usr/bin" ]; then
    if [ -n "$QT_ROOT" ] && [ -x "$QT_ROOT/bin/qmake" ]; then
        QT_BIN_DIR="$QT_ROOT/bin"
    else
        QT_BIN_DIR="/usr/lib/qt6/bin"
    fi
fi
QT_PLUGINS_SRC=""
for p in \
    "$QT_BIN_DIR/../plugins" \
    ${QT_ROOT:+"$QT_ROOT/plugins"} \
    /usr/lib/"$(uname -m)"-linux-gnu/qt6/plugins \
    /usr/lib/qt6/plugins; do
    if [ -d "$p/platforms" ]; then QT_PLUGINS_SRC="$p"; break; fi
done
if [ -z "$QT_PLUGINS_SRC" ]; then
    echo "HATA: Qt6 eklenti dizini bulunamadı (platforms/)." >&2
    exit 1
fi
echo "==> Qt eklentileri: $QT_PLUGINS_SRC"

# Gereksiz eklentileri ayıkla (paket boyutu + saldırı yüzeyi)
EXCLUDE_PLUGIN_DIRS='^(sqldrivers|qml|scenegraph|waylandcompositor|renderers|glcontexts)$'
for d in "$QT_PLUGINS_SRC"/*; do
    name="$(basename "$d")"
    if echo "$name" | grep -Eq "$EXCLUDE_PLUGIN_DIRS"; then
        continue
    fi
    cp -r "$d" "$APPDIR/usr/plugins/"
done

# --------------------------------------------------- çalışma zamanı kitaplıkları
echo "==> Bağımlı kütüphaneler kopyalanıyor (ldd)"
# Sistem çekirdek kitaplıkları paketlenmez (glibc, yükleyici, X11/GPU sürücüleri).
# Not: filtre dosya adı tabanlıdır; /lib, /lib64, /usr/lib... tüm yolları kapsar.
EXCLUDE='(linux-vdso|ld-linux|libc\.so|libm\.so|libpthread|libdl\.so|librt\.so|libresolv|libutil\.so|libgcc_s|libGL\.so|libEGL|libGLX|libGLES|libdrm|libgbm|libxcb-shm|libX11-xcb)'

copy_deps() {
    local elf="$1" lib base
    local tmpfile="$APPDIR/.ldd.$$"
    ldd "$elf" 2>/dev/null | awk '/=>/ {print $3} /^\// {print $1}' > "$tmpfile" || true
    while read -r lib; do
        [ -n "$lib" ] && [ -f "$lib" ] || continue
        if echo "$lib" | grep -Eq "$EXCLUDE"; then
            continue
        fi
        base="$(basename "$lib")"
        if [ ! -e "$APPDIR/usr/lib/$base" ]; then
            cp -L "$lib" "$APPDIR/usr/lib/"
        fi
    done < "$tmpfile"
    rm -f "$tmpfile"
    return 0
}

# Önce uygulama, sonra tüm eklentiler (üç tur: dolaylı bağımlılıklar için)
TMP_SO="$APPDIR/.solist.$$"
for _pass in 1 2 3; do
    copy_deps "$APPDIR/usr/bin/OptimusLock"
    find "$APPDIR/usr/lib" "$APPDIR/usr/plugins" -name '*.so*' -type f > "$TMP_SO"
    while IFS= read -r so; do
        copy_deps "$so"
    done < "$TMP_SO"
done
rm -f "$TMP_SO"

# ------------------------------------- OpenSSL 1.1 (Qt TLS eklentisi için)
# Qt 6.2.4'ün tls eklentisi OpenSSL 1.x ile derlenmiştir ve libssl.so.1.1'i
# dlopen(3) ile arar — ldd listesine düşmez, elle paketlenir. Pardus 23+
# üzerinde yalnızca OpenSSL 3 olduğundan sürüm kontrolü reddeder ve
# "TLS initialization failed" oluşur. AppRun'ın LD_LIBRARY_PATH ile ilk
# aradığı usr/lib altına konarak sistemdeki so.3'ün önüne geçer.
TLS_PLUGIN=""
for p in "$APPDIR/usr/plugins/tls"/*.so; do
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
        echo "  Qt TLS eklentisi OpenSSL 1.1 gerektirir; libssl1.1 paketini kurun" >&2
        echo "  veya OL_OPENSSL11_DIR=<dizin> ile yol gösterin." >&2
        exit 1
    fi
    cp -L "$SSL_SRC/libssl.so.1.1" "$SSL_SRC/libcrypto.so.1.1" "$APPDIR/usr/lib/"
    echo "    kaynak: $SSL_SRC/libssl.so.1.1, libcrypto.so.1.1"
else
    echo "==> TLS eklentisi OpenSSL 1.x gerektirmiyor — paketleme atlanıyor"
fi

# ------------------------------------------------------------------ appimagetool
if [ ! -x "$APPIMAGE_TOOL" ]; then
    echo "==> appimagetool indiriliyor"
    mkdir -p "$(dirname "$APPIMAGE_TOOL")"
    URL="https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-$ARCH.AppImage"
    curl -fL --retry 3 -o "$APPIMAGE_TOOL" "$URL"
    chmod +x "$APPIMAGE_TOOL"
fi

# ------------------------------------------------------------------ paketle
echo "==> AppImage üretiliyor"
OUT="$DIST/OptimusLock-$VERSION-$ARCH.AppImage"
rm -f "$OUT"

# appimagetool da bir AppImage'tir: FUSE yoksa çıkarma modunda çalışır
# (chroot/WSL'de /dev/fuse yoktur — extract-and-run her koşulda dene)
export ARCH
if ! APPIMAGE_EXTRACT_AND_RUN=1 "$APPIMAGE_TOOL" "$APPDIR" "$OUT"; then
    echo "==> extract-and-run başarısız; AppImage çıkarılıp doğrudan çalıştırılıyor"
    (cd /tmp && rm -rf .appimagetool_extracted && \
     "$APPIMAGE_TOOL" --appimage-extract >/dev/null 2>&1 || true)
    if [ -x /tmp/squashfs-root/AppRun ]; then
        /tmp/squashfs-root/AppRun "$APPDIR" "$OUT"
    else
        echo "HATA: appimagetool çalıştırılamadı." >&2
        exit 1
    fi
fi

[ -f "$OUT" ] || { echo "HATA: AppImage üretilemedi." >&2; exit 1; }
chmod +x "$OUT"

echo
echo "OK: $OUT ($(du -h "$OUT" | cut -f1))"
echo
echo "Kurulum (Pardus'ta):"
echo "  cp \"$OUT\" ~/OptimusLock.AppImage"
echo "  chmod +x ~/OptimusLock.AppImage"
echo "  ./OptimusLock.AppImage"
echo
echo "Not: Uygulama ilk açılışta kurulum sihirbazını açar."
echo "     Öğrenci bilgisayarlarında açılışta başlatma için uygulama"
echo "     sabit bir dizinde durmalıdır (örn. /opt veya ev dizini)."
