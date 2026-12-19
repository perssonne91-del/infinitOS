#!/bin/sh
# infinitOS disk installer
# Installs a minimal persistent infinitOS system onto a block device.
# Uses only BusyBox applets available in the live initramfs.
# The installed system boots directly from the disk root filesystem
# (no initramfs needed at runtime).

log() {
    echo "[installer] $*"
}

log "infinitOS disk installer starting"
log ""

# --- Detect block devices -------------------------------------------------
log "Detecting block devices..."
for d in /sys/block/*; do
    [ -e "$d" ] || continue
    name=${d##*/}
    case "$name" in
        loop*|ram*|zram*|fd*|sr*) continue ;;
    esac
    size=$(cat "$d/size" 2>/dev/null || echo 0)
    size_mb=$((size / 2048))
    if [ "$size_mb" -gt 100 ]; then
        log "  /dev/$name  (${size_mb} MB)"
    fi
done
log ""

# --- Ask for target disk --------------------------------------------------
log "WARNING: Installation will ERASE the selected disk!"
log "Type the disk name (e.g. sda) or 'cancel' to abort:"
read -r TARGET_DISK

if [ "$TARGET_DISK" = "cancel" ]; then
    log "Installation cancelled."
    exec setsid cttyhack sh
fi

TARGET="/dev/$TARGET_DISK"
if [ ! -b "$TARGET" ]; then
    log "ERROR: $TARGET is not a valid block device."
    exec setsid cttyhack sh
fi

log ""
log "You are about to ERASE $TARGET and install infinitOS."
log "Type 'YES' to confirm:"
read -r CONFIRM
if [ "$CONFIRM" != "YES" ]; then
    log "Installation cancelled."
    exec setsid cttyhack sh
fi

log ""
log "Starting installation on $TARGET..."

# --- Partition ------------------------------------------------------------
log "Creating partition table with fdisk..."

UEFI=0
[ -d /sys/firmware/efi ] && UEFI=1

if [ "$UEFI" = "1" ]; then
    log "UEFI boot detected - creating EFI + root partitions"
    fdisk "$TARGET" <<'FDISK_EOF'
o
n
p
1
+512M
t
1
c
n
p
2

w
FDISK_EOF
    EFI_PART="${TARGET}1"
    ROOT_PART="${TARGET}2"
else
    log "BIOS boot detected - creating single root partition"
    fdisk "$TARGET" <<'FDISK_EOF'
o
n
p
1

w
FDISK_EOF
    EFI_PART=""
    ROOT_PART="${TARGET}1"
fi

log "Waiting for partition devices..."
sleep 2

# --- Filesystem -----------------------------------------------------------
log "Creating ext2 filesystem on $ROOT_PART..."
mkfs.ext2 -q "$ROOT_PART" 2>/dev/null || {
    log "ERROR: mkfs.ext2 failed"
    exec setsid cttyhack sh
}

if [ -n "$EFI_PART" ]; then
    log "EFI partition $EFI_PART created"
    log "NOTE: FAT32 formatting tools not available in live env."
    log "You may need to format it manually after installation."
fi

# --- Mount ----------------------------------------------------------------
log "Mounting filesystems..."
mkdir -p /mnt/install/root /mnt/install/efi
mount -t ext2 "$ROOT_PART" /mnt/install/root 2>/dev/null || {
    log "ERROR: mount root failed"
    exec setsid cttyhack sh
}
if [ -n "$EFI_PART" ]; then
    mount -t vfat "$EFI_PART" /mnt/install/efi 2>/dev/null || true
fi

# --- Install rootfs -------------------------------------------------------
log "Installing root filesystem..."

R=/mnt/install/root
mkdir -p $R/bin $R/sbin $R/etc $R/proc $R/sys $R/dev $R/tmp $R/root $R/boot $R/mnt $R/usr/bin
mkdir -p $R/dev/pts

# Copy BusyBox and create applet symlinks
cp /bin/busybox $R/bin/busybox
for app in sh mount umount ls cat echo mkdir mknod sleep dmesg uname ps ip ifconfig hostname fdisk mkfs.ext2 setsid cttyhack reboot; do
    ln -sf busybox "$R/bin/$app" 2>/dev/null || true
done

# Configuration files
cp /etc/passwd $R/etc/passwd 2>/dev/null || printf 'root:x:0:0:root:/root:/bin/sh\n' > $R/etc/passwd
cp /etc/group $R/etc/group 2>/dev/null || printf 'root:x:0:\n' > $R/etc/group

# Init script for installed system
# The kernel mounts the root filesystem directly (root=/dev/XXX)
# so /init runs from the disk, not from an initramfs.
cat > $R/init <<'INIT_EOF'
#!/bin/sh
/bin/busybox --install -s /bin
hostname infinitOS
mount -t proc proc /proc
mount -t sysfs sysfs /sys
mount -t devtmpfs devtmpfs /dev
mount -t tmpfs tmpfs /tmp
mkdir -p /dev/pts /dev/shm
echo ""
echo " ========================================"
echo "   infinitOS installed system booted"
echo " ========================================"
echo "Kernel: $(uname -r)"
echo "Root device: $(mount | grep ' / ' | awk '{print $1}')"
echo ""
echo "Type 'help' for available commands."
echo ""
exec setsid cttyhack sh
INIT_EOF
chmod +x $R/init

# Copy kernel from live initramfs
KERNEL_SRC="/boot/vmlinuz"
if [ -f "$KERNEL_SRC" ]; then
    cp "$KERNEL_SRC" $R/boot/vmlinuz
    log "Kernel copied from live environment"
else
    log "WARNING: Kernel not found at $KERNEL_SRC"
fi

# Copy splash screen if available
[ -f /boot/splash.png ] && cp /boot/splash.png $R/boot/splash.png 2>/dev/null || true

# Copy files to EFI partition if present
if [ -n "$EFI_PART" ]; then
    mkdir -p /mnt/install/efi/boot/limine /mnt/install/efi/EFI/BOOT
    [ -f "$KERNEL_SRC" ] && cp "$KERNEL_SRC" /mnt/install/efi/boot/vmlinuz 2>/dev/null || true
    [ -f /boot/splash.png ] && cp /boot/splash.png /mnt/install/efi/boot/splash.png 2>/dev/null || true
fi

# --- Install Limine bootloader --------------------------------------------
log "Installing Limine bootloader..."

if [ -d /limine ]; then
    if [ "$UEFI" = "1" ]; then
        [ -f /limine/BOOTX64.EFI ] && cp /limine/BOOTX64.EFI /mnt/install/efi/EFI/BOOT/BOOTX64.EFI 2>/dev/null || true
        for f in limine-bios.sys limine-bios-cd.bin limine-uefi-cd.bin; do
            [ -f "/limine/$f" ] && cp "/limine/$f" /mnt/install/efi/boot/limine/ 2>/dev/null || true
        done
        log "Limine UEFI files copied to EFI partition"
    else
        [ -f /limine/limine-bios.sys ] && cp /limine/limine-bios.sys $R/boot/limine-bios.sys 2>/dev/null || true
        if [ -x /limine/limine ]; then
            /limine/limine bios-install $R 2>/dev/null && log "Limine BIOS installed" || log "WARNING: limine bios-install failed"
        fi
    fi
else
    log "WARNING: /limine not found in live environment"
fi

# --- Write Limine config --------------------------------------------------
# The installed system boots the kernel directly with root=/dev/XXX
# No initramfs module is needed.
log "Writing Limine configuration..."

ROOT_DEV=${ROOT_PART##*/}

if [ "$UEFI" = "1" ]; then
    LIMINE_CONF=/mnt/install/efi/boot/limine/limine.conf
    mkdir -p /mnt/install/efi/boot/limine
    KERNEL_PATH="boot():/boot/vmlinuz"
else
    LIMINE_CONF=$R/boot/limine/limine.conf
    mkdir -p $R/boot/limine
    KERNEL_PATH="boot():/boot/vmlinuz"
fi

cat > "$LIMINE_CONF" <<LIMINE_EOF
default_entry: 1
timeout: 3
wallpaper: boot():/boot/splash.png
wallpaper_style: stretched

/infinitOS
    protocol: linux
    path: $KERNEL_PATH
    cmdline: console=tty0 console=ttyS0,115200 rdinit=/init quiet root=/dev/$ROOT_DEV rw
LIMINE_EOF

# --- Done -----------------------------------------------------------------
log ""
log "========================================"
log "Installation complete!"
log "========================================"
log ""
log "infinitOS has been installed on $TARGET"
log "Root partition: $ROOT_PART"
log ""
log "NOTE: For UEFI systems, you may need to format the EFI partition"
log "with a FAT32 filesystem and re-copy the Limine files."
log ""
log "Rebooting in 10 seconds... (press Ctrl+C to cancel)"
sleep 10
reboot -f
