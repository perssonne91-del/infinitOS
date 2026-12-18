# infinitOS architecture

## Current boundary

The Linux preview is an x86-64 live system built from a real Linux kernel, Limine and BusyBox. Linux provides the kernel and device model; Limine provides the boot handoff; BusyBox provides the initramfs user space. The CI runner is only a build and test host.

This is not an original-kernel implementation. The former freestanding source files remain untouched in the repository for reference, but they are not part of this Linux build.

## Boot and user space

1. Limine displays the generated `boot/splash.png` wallpaper and loads `boot/vmlinuz` and `boot/initramfs.cpio.gz` using the Linux protocol with quiet informational output.
2. Linux unpacks the initramfs and executes `/init`.
3. The init script mounts procfs, sysfs, devtmpfs and tmpfs.
4. BusyBox installs its applet links and starts a real shell on the console.

The normal entry starts the shell. The self-test entry additionally checks real kernel and user-space interfaces before starting it.

## Kernel layers supplied by Linux

- x86-64 CPU, exceptions, interrupts, timers and memory management.
- Processes, threads, scheduling and system calls.
- PCI discovery, AHCI/SATA, USB xHCI and mass-storage drivers in the current configuration.
- Intel Ethernet drivers and the Linux network stack in the current configuration.
- PS/2 keyboard and mouse input, serial and VGA consoles.
- VFS, procfs, sysfs, devtmpfs, tmpfs, ELF and script binary support.

These options are enabled in `linux/kernel.config`; they are not a promise of support for every controller, chipset or physical machine.

## Desktop and applications

The current preview has a text console, not the Liquid Glass desktop. A graphical session requires a display server or a custom user-space compositor, input integration and real applications. Each infinitOS application must perform its stated function before it is described as working.

Vibz Music remains unintegrated until its content usage rights are clear and the system has real networking and audio playback. No music or artwork is copied into this branch.

## Windows compatibility

Linux does not automatically run Windows `.exe` files. A future compatibility layer would need PE/COFF loading, an x86-64 ABI, Win32 APIs, graphics/audio integration and an isolated security policy. No such compatibility is claimed in this preview.

## Live USB and installer

The ISO is a live optical-boot preview. It does not install to a disk and must not be treated as a safe installer. A future installer must identify the exact target device, require explicit confirmation and avoid unintended writes.

## Build quality gates

- Pin the Linux source commit and keep generated files out of Git.
- Build with the kernel's configuration checks.
- Boot BIOS and UEFI images in QEMU.
- Require the real userspace self-test marker and reject kernel panics.
- Keep hardware claims limited to tested configurations.
