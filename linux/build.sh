#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR=${BUILD_DIR:-"$ROOT/build"}
case "$BUILD_DIR" in
    /*) ;;
    *) BUILD_DIR="$ROOT/$BUILD_DIR" ;;
esac
LINUX_VERSION=v6.12.99
LINUX_COMMIT=720e8bcaa674dfa40b989207d6cdb44b3aaa8db6
LINUX_REPO=${LINUX_REPO:-https://github.com/gregkh/linux.git}
LINUX_SRC=${LINUX_SRC:-"$BUILD_DIR/linux-src"}
LINUX_BUILD_DIR=${LINUX_BUILD_DIR:-"$BUILD_DIR/linux"}
LIMINE_DIR=${LIMINE_DIR:-"$ROOT/limine"}
BUSYBOX=${BUSYBOX:-/bin/busybox}
JOBS=${JOBS:-2}
INFINITOS_WINE=${INFINITOS_WINE:-0}

if [ "$INFINITOS_WINE" = "1" ]; then
    command -v "${MINGW_CC:-x86_64-w64-mingw32-gcc}" >/dev/null 2>&1 || {
        echo "MinGW-w64 x86-64 compiler is required for INFINITOS_WINE=1" >&2
        exit 1
    }
    if [ ! -x "${WINE_BIN_DIR:-/usr/lib/wine}/wine64" ]; then
        echo "Wine x86-64 loader is required for INFINITOS_WINE=1" >&2
        exit 1
    fi
fi

if [ ! -x "$BUSYBOX" ]; then
    echo "BusyBox static is required at $BUSYBOX" >&2
    exit 1
fi
if [ ! -x "$LIMINE_DIR/limine" ]; then
    echo "Limine is required at $LIMINE_DIR" >&2
    exit 1
fi
mkdir -p "$BUILD_DIR"
if [ ! -d "$LINUX_SRC/.git" ]; then
    rm -rf "$LINUX_SRC"
    git clone --depth 1 --branch "$LINUX_VERSION" "$LINUX_REPO" "$LINUX_SRC"
fi
actual_commit=$(git -C "$LINUX_SRC" rev-parse HEAD)
if [ "$actual_commit" != "$LINUX_COMMIT" ]; then
    echo "Expected Linux $LINUX_VERSION at $LINUX_COMMIT, found $actual_commit" >&2
    exit 1
fi

mkdir -p "$LINUX_BUILD_DIR"
make -C "$LINUX_SRC" O="$LINUX_BUILD_DIR" tinyconfig
if [ "$INFINITOS_WINE" = "1" ]; then
    "$LINUX_SRC/scripts/kconfig/merge_config.sh" -O "$LINUX_BUILD_DIR" -m \
        "$LINUX_BUILD_DIR/.config" "$ROOT/linux/kernel.config" "$ROOT/linux/kernel-wine.config"
else
    "$LINUX_SRC/scripts/kconfig/merge_config.sh" -O "$LINUX_BUILD_DIR" -m \
        "$LINUX_BUILD_DIR/.config" "$ROOT/linux/kernel.config"
fi
make -C "$LINUX_SRC" O="$LINUX_BUILD_DIR" olddefconfig
make -C "$LINUX_SRC" O="$LINUX_BUILD_DIR" -j"$JOBS" bzImage
make -C "$LINUX_SRC" O="$LINUX_BUILD_DIR" usr/gen_init_cpio

python3 "$ROOT/linux/make_splash.py" "$BUILD_DIR/splash.png"

INITRAMFS_LIST="$BUILD_DIR/initramfs.list"
sed -e "s|@BUSYBOX@|$BUSYBOX|g" \
    -e "s|@INIT@|$ROOT/linux/init|g" \
    -e "s|@ROOT@|$ROOT|g" \
    -e "s|@LIMINE_DIR@|$LIMINE_DIR|g" \
    -e "s|@KERNEL@|$LINUX_BUILD_DIR/arch/x86/boot/bzImage|g" \
    -e "s|@SPLASH@|$BUILD_DIR/splash.png|g" \
    "$ROOT/linux/initramfs.list.in" > "$INITRAMFS_LIST"
if [ "$INFINITOS_WINE" = "1" ]; then
    python3 "$ROOT/linux/wine_payload.py" "$ROOT" "$BUILD_DIR" "$INITRAMFS_LIST"
fi
"$LINUX_BUILD_DIR/usr/gen_init_cpio" "$INITRAMFS_LIST" > "$BUILD_DIR/initramfs.cpio"
gzip -9 -c "$BUILD_DIR/initramfs.cpio" > "$BUILD_DIR/initramfs.cpio.gz"

ISO_ROOT="$BUILD_DIR/iso_root"
ISO="$BUILD_DIR/infinitOS.iso"
rm -rf "$ISO_ROOT"
mkdir -p "$ISO_ROOT/boot/limine" "$ISO_ROOT/EFI/BOOT"
cp "$LINUX_BUILD_DIR/arch/x86/boot/bzImage" "$ISO_ROOT/boot/vmlinuz"
cp "$BUILD_DIR/initramfs.cpio.gz" "$ISO_ROOT/boot/initramfs.cpio.gz"
cp "$BUILD_DIR/splash.png" "$ISO_ROOT/boot/splash.png"
cp "$LIMINE_DIR/limine-bios.sys" "$LIMINE_DIR/limine-bios-cd.bin" \
    "$LIMINE_DIR/limine-uefi-cd.bin" "$ISO_ROOT/boot/limine/"
cp "$LIMINE_DIR/BOOTX64.EFI" "$ISO_ROOT/EFI/BOOT/"
if [ "${INFINITOS_TEST:-0}" = "1" ]; then
    sed 's/^default_entry: 1/default_entry: 2/' "$ROOT/limine.conf" \
        > "$ISO_ROOT/boot/limine/limine.conf"
else
    cp "$ROOT/limine.conf" "$ISO_ROOT/boot/limine/limine.conf"
fi
xorriso -as mkisofs -R -r -J \
    -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 \
    -boot-info-table --efi-boot boot/limine/limine-uefi-cd.bin \
    -efi-boot-part --efi-boot-image --protective-msdos-label \
    "$ISO_ROOT" -o "$ISO"
"$LIMINE_DIR/limine" bios-install "$ISO"
(cd "$BUILD_DIR" && sha256sum infinitOS.iso > infinitOS.iso.sha256)
echo "Built $ISO"
