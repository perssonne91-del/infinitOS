# infinitOS

**A new independent operating system project for x86-64 PCs.**

infinitOS is an original kernel project. It does not use the Linux, Windows or BSD kernel. The current boot stage uses Limine as a bootloader; Limine is not the OS kernel. GitHub Actions uses Ubuntu only as a build machine.

## Current milestone

- [x] Automated x86-64 bootable ISO build (BIOS + UEFI boot entries).
- [x] Freestanding C kernel entry.
- [x] Limine framebuffer request and first graphical desktop prototype.
- [ ] Keyboard and mouse input.
- [ ] Memory manager, interrupts and scheduler.
- [ ] User processes and capability-based application sandbox.
- [ ] Storage, USB, network and audio drivers.
- [ ] Native GPU drivers and gaming stack.
- [ ] PE loader and Win32 compatibility for Windows .exe applications.
- [ ] Installer, disk partitioning, recovery and signed updates.

## Desktop preview

The current kernel draws a simple desktop directly to the firmware-provided 32-bit RGB framebuffer. It is a visual prototype, not yet a complete graphical environment: there are no working windows, app launcher, keyboard/mouse handling or settings yet.

## Build and download

Every push to `main` triggers GitHub Actions. Open **Actions → Build infinitOS → latest successful run → Artifacts → infinitOS-iso** to download the ISO. Artifacts are retained for 14 days.

## Compatibility and safety

The current target is x86-64 Intel/AMD PCs with BIOS or UEFI firmware and a compatible framebuffer. It is not guaranteed to boot on every PC. Test in a virtual machine first; do not install this early prototype on a computer containing important data. It is not yet a disk installer or a daily-use OS.

## License

Original infinitOS source: MIT. Third-party components retain their own licenses.
