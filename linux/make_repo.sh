#!/usr/bin/env bash
# OptimusLock — Pardus/Debian için APT deposu üretir.
#
# Pardus Yazılım Merkezi, python3-apt üzerinden sistemdeki APT kaynaklarını
# tarar; uygulamanın mağazada listelenmesi için .deb dosyasının bir APT
# deposunda olması gerekir.
#
# NOT (25.12.2026): Düz ("flat", "deb <url> ./") düzen yerine standart
# "dists/" düzeni kullanılıyor. Nedeni: Netlify CDN'i "/apt/./Packages"
# gibi nokta-segmentli yolları normalleştirmiyor ve 404 döndürüyor;
# apt ise düz depolarda literal "./" yolu gönderiyor. "dists/" düzeni
# nokta segment içermediğinden her CDN'de çalışır.
#
# Kullanım:
#   linux/make_repo.sh [girdi_deb_dizini] [çıktı_depо_dizini]
#   varsayılanlar: dist/  →  dist/apt
#
# İmzalama (önerilir — apt "unsigned" uyarısı vermesin):
#   OL_GPG_KEY=<anahtar-id> linux/make_repo.sh
#   (anahtar yoksa atlanır; depo [trusted=yes] ile kullanılır)
#
# Çıktı ağacı:
#   <çıktı>/
#     pool/optimuslock_1.0.0_amd64.deb
#     dists/pardus/main/binary-amd64/Packages  Packages.gz
#     dists/pardus/Release   [InRelease  Release.gpg]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
IN_DIR="${1:-$ROOT/dist}"
OUT_DIR="${2:-$IN_DIR/apt}"
ARCH="$(dpkg --print-architecture 2>/dev/null || echo amd64)"
SUITE="pardus"
COMP="main"

command -v dpkg-scanpackages >/dev/null 2>&1 || {
    echo "HATA: dpkg-scanpackages bulunamadı (sudo apt install dpkg-dev)." >&2
    exit 1
}

POOL_DIR="$OUT_DIR/pool"
BIN_DIR="$OUT_DIR/dists/$SUITE/$COMP/binary-$ARCH"
# Eski "flat" düzen artıkları (kökteki .deb, Packages, Release) temizlenir
rm -f "$OUT_DIR"/*.deb "$OUT_DIR"/Packages* "$OUT_DIR"/Release* "$OUT_DIR"/InRelease
rm -rf "$OUT_DIR/pool" "$OUT_DIR/dists"
mkdir -p "$POOL_DIR" "$BIN_DIR"

copied=0
for deb in "$IN_DIR"/*.deb; do
    [ -f "$deb" ] || continue
    # trixie/bookworm ayrımı yapmaksızın tüm .deb'leri al
    cp -f "$deb" "$POOL_DIR/"
    copied=$((copied + 1))
done
[ "$copied" -gt 0 ] || { echo "HATA: $IN_DIR içinde .deb bulunamadı." >&2; exit 1; }

echo "==> $copied paket pool/ altına kopyalandı → $POOL_DIR"

# Filename alanları depo köküne göre üretilir: pool/optimuslock_...deb
cd "$OUT_DIR"
dpkg-scanpackages --arch "$ARCH" pool /dev/null > "$BIN_DIR/Packages"
gzip -9c "$BIN_DIR/Packages" > "$BIN_DIR/Packages.gz"

DATE_RFC="$(date -Ru)"
SUM_MD5="$(md5sum "$BIN_DIR/Packages" | cut -d' ' -f1)"
SUM_SHA256="$(sha256sum "$BIN_DIR/Packages" | cut -d' ' -f1)"
SZ="$(stat -c %s "$BIN_DIR/Packages")"
SZGZ="$(stat -c %s "$BIN_DIR/Packages.gz")"

REL="$OUT_DIR/dists/$SUITE/Release"
cat > "$REL" <<EOF
Origin: OptimusLock
Label: OptimusLock
Suite: $SUITE
Codename: $SUITE
Architectures: $ARCH
Components: $COMP
Date: $DATE_RFC
Description: OptimusLock BT sınıfı bilgisayar yönetim paketleri
EOF

cat >> "$REL" <<EOF
MD5Sum:
 $SUM_MD5 $SZ $COMP/binary-$ARCH/Packages
 $(md5sum "$BIN_DIR/Packages.gz" | cut -d' ' -f1) $SZGZ $COMP/binary-$ARCH/Packages.gz
SHA256:
 $SUM_SHA256 $SZ $COMP/binary-$ARCH/Packages
 $(sha256sum "$BIN_DIR/Packages.gz" | cut -d' ' -f1) $SZGZ $COMP/binary-$ARCH/Packages.gz
EOF

if [ -n "${OL_GPG_KEY:-}" ] && command -v gpg >/dev/null 2>&1; then
    echo "==> Release imzalanıyor (anahtar: $OL_GPG_KEY)"
    gpg --batch --yes -u "$OL_GPG_KEY" --digest-algo SHA256 \
        --armor --detach-sign -o "$REL.gpg" "$REL"
    gpg --batch --yes -u "$OL_GPG_KEY" --digest-algo SHA256 \
        --clearsign -o "$OUT_DIR/dists/$SUITE/InRelease" "$REL"
else
    echo "==> İmzalama atlandı (OL_GPG_KEY verilmedi) — depo [trusted=yes] kullanılmalı"
fi

echo
echo "OK: APT deposu hazır → $OUT_DIR"
echo
echo "Kullanım (Pardus/Debian üzerinde):"
echo "  echo 'deb [trusted=yes] https://optimuslock.netlify.app/apt $SUITE $COMP' \\"
echo "      | sudo tee /etc/apt/sources.list.d/optimuslock.list"
echo "  sudo apt update && sudo apt install optimuslock"
