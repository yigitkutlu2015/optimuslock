#!/usr/bin/env bash
# OptimusLock — Yönetim ve Dijital Pano için .deb paketleri (fat)
#
# build_deb.sh ile aynı mantık: Qt kütüphaneleri ve tüm çalışma zamanı
# bağımlılıkları paketin içine kopyalanır; hedef sistemde Qt6 gerekmez.
#
# Kullanım:
#   linux/build_deb_ek.sh [yonetim|pano|hepsi]     (varsayılan: hepsi)
#
# Çıktı:
#   dist/optimuslock-yonetim_1.0.0_amd64.deb
#   dist/optimuslock-pano_1.0.0_amd64.deb
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD="${OL_BUILD_DIR:-$ROOT/build-linux}"
DIST="$ROOT/dist"

need() {
    command -v "$1" >/dev/null 2>&1 || {
        echo "HATA: '$1' bulunamadı. Gereksinimler:" >&2
        echo "  sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools libgl1-mesa-dev" >&2
        exit 1
    }
}
need cmake
need ninja
need dpkg-deb
need ldd

QT_ROOT=""
if pkg-config --exists Qt6Widgets 2>/dev/null; then
    :
elif [ -e /usr/lib/"$(uname -m)"-linux-gnu/cmake/Qt6/Qt6Config.cmake ] \
   || [ -e /usr/lib/cmake/Qt6/Qt6Config.cmake ]; then
    :
else
    for d in /opt/Qt-*/lib/cmake/Qt6; do
        if [ -e "$d/Qt6Config.cmake" ]; then QT_ROOT="${d%/lib/cmake/Qt6}"; break; fi
    done
    [ -n "$QT_ROOT" ] || { echo "HATA: Qt6 geliştirme dosyaları bulunamadı." >&2; exit 1; }
    echo "==> Qt kök dizini: $QT_ROOT"
fi
if [ -n "$QT_ROOT" ]; then
    export LD_LIBRARY_PATH="$QT_ROOT/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi

VERSION="$(sed -n 's/^project(OptimusLock VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")"
[ -n "$VERSION" ] || VERSION="1.0.0"
ARCH="$(dpkg --print-architecture)"

QT_PLUGINS_SRC=""
for p in \
    ${QT_ROOT:+"$QT_ROOT/plugins"} \
    /usr/lib/"$(uname -m)"-linux-gnu/qt6/plugins \
    /usr/lib/qt6/plugins \
    "$(dirname "$(command -v qmake6 || echo /usr/lib/qt6/bin)")/../plugins"; do
    if [ -d "$p/platforms" ]; then QT_PLUGINS_SRC="$p"; break; fi
done
[ -n "$QT_PLUGINS_SRC" ] || { echo "HATA: Qt6 eklenti dizini bulunamadı." >&2; exit 1; }

# ---------------------------------------------------------------- tek paket
# $1 exe adı, $2 paket adı, $3 açıklama (Description ilk satırı)
paketle() {
    local EXE="$1" PKG="$2" DESC="$3"
    local LIBDIR="usr/lib/$EXE"
    local OUT="$DIST/${PKG}_${VERSION}_${ARCH}.deb"
    local STAGE="$BUILD/debroot-$PKG"

    echo
    echo "==> $PKG $VERSION — .deb (kendinden bağımlı) — $ARCH"

    if [ ! -x "$BUILD/$EXE" ] || [ "$ROOT/CMakeLists.txt" -nt "$BUILD/$EXE" ]; then
        cmake --build "$BUILD" --target "$EXE" --parallel
    fi
    local BIN="$BUILD/$EXE"
    [ -x "$BIN" ] || { echo "HATA: $BIN derlenemedi." >&2; exit 1; }

    rm -rf "$STAGE"
    install -D -m755 "$BIN" "$STAGE/$LIBDIR/$EXE"
    mkdir -p "$STAGE/$LIBDIR/lib" "$STAGE/$LIBDIR/plugins" "$STAGE/usr/bin"

    cat > "$STAGE/usr/bin/$EXE" <<EOF
#!/bin/sh
# $EXE açtırıcı — paket içi Qt kütüphanelerini kullanır.
HERE=/usr/lib/$EXE
export LD_LIBRARY_PATH="\$HERE/lib\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH}"
export QT_PLUGIN_PATH="\$HERE/plugins"
export QT_QPA_PLATFORM_PLUGIN_PATH="\$HERE/plugins/platforms"
exec "\$HERE/$EXE" "\$@"
EOF
    chmod 755 "$STAGE/usr/bin/$EXE"

    # Qt eklentileri
    local EXCLUDE_PLUGIN_DIRS='^(sqldrivers|qml|scenegraph|waylandcompositor|renderers|glcontexts)$'
    local d name
    for d in "$QT_PLUGINS_SRC"/*; do
        name="$(basename "$d")"
        echo "$name" | grep -Eq "$EXCLUDE_PLUGIN_DIRS" && continue
        cp -r "$d" "$STAGE/$LIBDIR/plugins/"
    done

    # Masaüstü girişi, ikon, belgeler
    install -D -m644 "$ROOT/linux/$EXE.desktop" \
        "$STAGE/usr/share/applications/$EXE.desktop"
    install -D -m644 "$ROOT/linux/$4" \
        "$STAGE/usr/share/metainfo/$4"
    install -D -m644 "$ROOT/resources/optimuslock.png" \
        "$STAGE/usr/share/icons/hicolor/256x256/apps/$EXE.png"
    mkdir -p "$STAGE/usr/share/doc/$EXE"
    install -D -m644 "$ROOT/README.md" "$STAGE/usr/share/doc/$EXE/README.md"
    cat > "$STAGE/usr/share/doc/$EXE/copyright" <<'EOF'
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
    chmod 644 "$STAGE/usr/share/doc/$EXE/copyright"

    # Çalışma zamanı kütüphaneleri
    local EXCLUDE='(linux-vdso|ld-linux|libc\.so|libm\.so|libpthread|libdl\.so|librt\.so|libresolv|libutil\.so|libgcc_s|libGL\.so|libEGL|libGLX|libGLES|libdrm|libgbm|libxcb-shm|libX11-xcb)'
    copy_deps() {
        local elf="$1" lib base
        local tmpfile="$STAGE/.ldd.$$"
        ldd "$elf" 2>/dev/null | awk '/=>/ {print $3} /^\// {print $1}' > "$tmpfile" || true
        while read -r lib; do
            [ -n "$lib" ] && [ -f "$lib" ] || continue
            if echo "$lib" | grep -Eq "$EXCLUDE"; then continue; fi
            base="$(basename "$lib")"
            if [ ! -e "$STAGE/$LIBDIR/lib/$base" ]; then
                cp -L "$lib" "$STAGE/$LIBDIR/lib/"
            fi
        done < "$tmpfile"
        rm -f "$tmpfile"
        return 0
    }

    local TMP_SO="$STAGE/.solist.$$" _pass so
    for _pass in 1 2 3; do
        copy_deps "$STAGE/$LIBDIR/$EXE"
        find "$STAGE/$LIBDIR/lib" "$STAGE/$LIBDIR/plugins" -name '*.so*' -type f > "$TMP_SO"
        while IFS= read -r so; do copy_deps "$so"; done < "$TMP_SO"
    done
    rm -f "$TMP_SO"

    # OpenSSL 1.1 (Qt TLS eklentisi 1.x ile derlenmişse)
    local TLS_PLUGIN="" p
    for p in "$STAGE/$LIBDIR/plugins/tls"/*.so; do
        [ -f "$p" ] || continue
        if grep -qa 'built with OpenSSL 1.x' "$p"; then TLS_PLUGIN="$p"; break; fi
    done
    if [ -n "$TLS_PLUGIN" ]; then
        local SSL_SRC=""
        for d in ${OL_OPENSSL11_DIR:+"$OL_OPENSSL11_DIR"} \
                 /usr/lib/"$(uname -m)"-linux-gnu \
                 /usr/lib64 /lib/"$(uname -m)"-linux-gnu /usr/local/lib; do
            [ -n "$d" ] && [ -f "$d/libssl.so.1.1" ] && [ -f "$d/libcrypto.so.1.1" ] && SSL_SRC="$d" && break
        done
        if [ -z "$SSL_SRC" ]; then
            echo "HATA: libssl.so.1.1 / libcrypto.so.1.1 bulunamadı." >&2
            exit 1
        fi
        cp -L "$SSL_SRC/libssl.so.1.1" "$SSL_SRC/libcrypto.so.1.1" "$STAGE/$LIBDIR/lib/"
    fi

    # Sistem bağımlılıkları
    declare -A SEEN=()
    DEPS=()
    add_dep() {
        local p="$1" nm="${1%% *}"
        [ -n "$p" ] || return 0
        [ -z "${SEEN[$nm]:-}" ] || return 0
        SEEN[$nm]=1
        DEPS+=("$p")
    }
    local GLIBC_VER=""
    GLIBC_VER="$(ldd --version 2>/dev/null | head -n1 | grep -oE '[0-9]+\.[0-9]+$' || true)"
    if [ -n "$GLIBC_VER" ]; then add_dep "libc6 (>= $GLIBC_VER)"; fi

    local TMP_ALL="$STAGE/.alldeps.$$" path base line pkg
    {
        ldd "$STAGE/$LIBDIR/$EXE" 2>/dev/null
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
    local DEPSTR
    DEPSTR="$(printf '%s, ' "${DEPS[@]}")"
    DEPSTR="${DEPSTR%, }"

    mkdir -p "$STAGE/DEBIAN"
    local SIZE_KB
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
Description: $DESC
 Qt kütüphaneleri paketin içindedir; hedef sistemde Qt6 kurulu olması
 gerekmez.
EOF
    chmod 644 "$STAGE/DEBIAN/control"
    chmod 755 "$STAGE/DEBIAN"

    mkdir -p "$DIST"
    rm -f "$OUT"
    dpkg-deb --build --root-owner-group -Zxz "$STAGE" "$OUT" >/dev/null
    echo "OK: $OUT ($(du -h "$OUT" | cut -f1))"
    dpkg-deb -I "$OUT" | sed -n '1,14p'
}

case "${1:-hepsi}" in
    yonetim)
        paketle OptimusLockYonetim optimuslock-yonetim \
            "OptimusLock Yönetim — ana yönetim programı" \
            optimuslock-yonetim.metainfo.xml
        ;;
    pano)
        paketle OptimusLockPano optimuslock-pano \
            "OptimusLock Dijital Pano — tam ekran sınıf panosu" \
            optimuslock-pano.metainfo.xml
        ;;
    hepsi)
        paketle OptimusLockYonetim optimuslock-yonetim \
            "OptimusLock Yönetim — ana yönetim programı" \
            optimuslock-yonetim.metainfo.xml
        paketle OptimusLockPano optimuslock-pano \
            "OptimusLock Dijital Pano — tam ekran sınıf panosu" \
            optimuslock-pano.metainfo.xml
        ;;
    *)
        echo "Kullanım: $0 [yonetim|pano|hepsi]" >&2
        exit 2
        ;;
esac
