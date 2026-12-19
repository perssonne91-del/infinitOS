# infinitOS

**Experimental Linux-based x86-64 live preview.**

This branch boots a real Linux kernel with Limine and a BusyBox initramfs. It is not an original-kernel project and it is not a complete operating system. Limine displays an original `infinitOS / beyond limit` splash; the post-boot interface is a text console, and the Liquid Glass desktop has not been ported to this Linux branch.

## What works in this preview

- BIOS and UEFI optical boot through Limine, tested with QEMU.
- An original generated splash wallpaper with the infinitOS infinity mark and `beyond limit` branding.
- Linux kernel `v6.12.99`, pinned to commit `720e8bcaa674dfa40b989207d6cdb44b3aaa8db6`.
- Real initramfs execution, ELF and script binaries, `/proc`, `/sys`, `/dev`, devtmpfs and tmpfs.
- A real BusyBox shell with commands such as `uname`, `ps`, `ls`, `cat`, `mount`, `ip` and `ifconfig`.
- A real hardware report with CPU/DMI information, PCI/USB IDs, bound drivers and network interfaces.
- A self-test boot entry that checks the real process, sysfs, device and network-sysfs interfaces.
- A disk installer boot entry (`Install infinitOS on disk`) that partitions a target disk, creates a filesystem, installs a minimal persistent root filesystem with BusyBox, and configures the Limine bootloader for direct kernel boot with `root=/dev/XXX`.
- An optional Wine x86-64 payload that executes a real PE32+ program and verifies Win32 file I/O (see [Wine compatibility](docs/WINE.md)).
- Kernel configuration for AHCI/SATA, USB xHCI and mass storage, Intel Ethernet, PS/2 input, serial and VGA consoles. These are build-time capabilities, not a claim of support for every device.

The QEMU logs also show real driver discovery for AHCI, Intel Ethernet and PS/2 devices. Network configuration, Wi-Fi, Bluetooth and audio are not implemented as user-facing services.

## What is not implemented

- Liquid Glass windows, animations and the infinitOS application suite.
- A safe/graphical installer. The disk installer is a text-mode proof of concept: it uses BusyBox `fdisk` and `mkfs.ext2`, does not format the EFI system partition as FAT32, and has not been tested on physical hardware. Use only on disposable disks.
- Wi-Fi, Bluetooth, audio, accelerated graphics or a graphical session.
- General Windows `.exe` and Win32 compatibility. Only the optional x86-64 PE32+ file-I/O milestone is included; 32-bit applications, GUI applications and games remain unsupported.
- The custom infinitOS per-application sandbox, signed updates and verified Secure Boot.
- A daily-use or production-ready operating system.

## Build

The build downloads the pinned Linux source into `build/linux-src` and keeps all generated files under `build/`. It requires a static BusyBox at `/bin/busybox` and Limine in `./limine`.

On Debian/Ubuntu, the main build dependencies are:

```sh
sudo apt-get install build-essential flex bison bc cpio busybox-static \
  libelf-dev libssl-dev xz-utils git python3 xorriso
```

For the optional Wine payload, also install `wine64 libwine gcc-mingw-w64-x86-64 fonts-dejavu-core`. The normal `make iso` build does not include Wine.

Clone Limine's `v8.7.0-binary` release into `limine`, then run:

```sh
make iso
```

To build the ISO whose default boot entry runs the userspace self-test:

```sh
INFINITOS_TEST=1 make iso
```

To include the Wine compatibility milestone and its required PE32+ self-test:

```sh
INFINITOS_WINE=1 INFINITOS_TEST=1 make iso
```

The normal entry starts the BusyBox shell directly. The self-test entry prints `INFINITOS_REAL_TEST_OK` only when its real checks pass, then starts the shell. Wine builds additionally require the loader status and the file written by the Windows test program before printing `INFINITOS_WINE_TEST_OK`.

For an existing source/build tree, `LINUX_SRC`, `LINUX_BUILD_DIR`, `LIMINE_DIR` and `BUSYBOX` can be supplied as environment variables. See [the Linux base guide](docs/LINUX_BASE.md) and [the Wine guide](docs/WINE.md) for details.

## Disk installer

The ISO includes a third boot entry, **Install infinitOS on disk**, which launches a text-mode installer (`/bin/installer`). The installer:

1. Lists block devices larger than 100 MB.
2. Asks for a target disk name and a `YES` confirmation (the disk is erased).
3. Creates a partition table with BusyBox `fdisk` (single root partition for BIOS, EFI + root for UEFI).
4. Creates an ext2 filesystem on the root partition.
5. Copies BusyBox, configuration files, a generated `/init`, the kernel and the splash screen onto the target.
6. Copies Limine bootloader files and writes a `limine.conf` that boots the kernel directly with `root=/dev/<root-part> rw` (no initramfs at runtime).
7. Reboots into the installed system.

**Limitations:** the installer is a proof of concept. It does not format the EFI partition as FAT32 (no `mkfs.vfat` in the live environment), has not been tested on physical hardware, and the installed system is a minimal BusyBox console, not a graphical desktop. Use only on disposable disks.

## Test

The GitHub Actions workflow builds the ISO and checks the kernel release and `INFINITOS_REAL_TEST_OK` marker in both BIOS and UEFI QEMU boots. Wine-enabled builds also require `INFINITOS_WINE_LOADER_RC=0`, `INFINITOS_WINE_EXEC_OK` and `INFINITOS_WINE_TEST_OK`. `linux/qemu_smoke.sh` waits for the markers instead of waiting for a fixed timeout. Kernel informational messages are quiet on the graphical console; serial userspace diagnostics remain available. A successful boot does not prove support for physical hardware, every UTM configuration or every Windows application.

## Engineering documents

- [Linux base and current scope](docs/LINUX_BASE.md)
- [Wine compatibility milestone](docs/WINE.md)
- [Architecture](docs/ARCHITECTURE.md)
- [Security model and limits](docs/SECURITY.md)
- [Run in UTM](docs/UTM.md)
- [Dell Vostro 1500 hardware notes](docs/VOSTRO_1500.md)
- [Desktop roadmap](docs/DESKTOP_FEATURES.md)
- [Hardware and compatibility roadmap](docs/TASK_MANAGER_AND_COMPATIBILITY.md)

## License

Linux and BusyBox are third-party components and retain their own licenses, including the GNU GPL. Limine retains its own license. The optional Wine payload retains the Wine LGPL license and its distribution copyright notice. This branch does not relicense those third-party components.
