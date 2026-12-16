# infinitOS

**An independent operating-system project. Active target: infinitOS x64.**

infinitOS is an original kernel project. It does not use the Linux, Windows or BSD kernel. The current boot stage uses Limine as a third-party bootloader; Limine is not the OS kernel. GitHub Actions uses Ubuntu only as a build machine.

## Editions and order

1. **infinitOS x64** — first development target for compatible Intel/AMD x86-64 PCs.
2. **infinitOS x32** — separate IA-32 build after the x64 foundation is stable. Some, but not all, Intel Atom processors support 32-bit-only operation.
3. **infinitOS Mobile** — future ARM64 port for selected Android phones with device-specific boot support, drivers and an unlockable bootloader. It will not support every phone.

## Current implementation status

- [x] Freestanding x86-64 C kernel entry.
- [x] Limine framebuffer request.
- [x] Static graphical desktop preview with nine default-app tiles.
- [x] Automated ISO build for BIOS/UEFI boot paths.
- [x] QEMU optical and raw-image boot smoke tests (latest run must still be checked after each change).
- [ ] CPU exceptions, interrupt descriptor table and timer.
- [ ] Physical and virtual memory managers.
- [ ] Keyboard and mouse input.
- [ ] Scheduler, user mode, processes and system calls.\n- [ ] Task Manager (process list, CPU/RAM and available device metrics; depends on process and telemetry APIs).
- [ ] Storage drivers, partitions and filesystems.
- [ ] Network, USB, audio and GPU drivers (device-specific; no universal hardware compatibility claim).
- [ ] Window manager, compositor and functional desktop shell.
- [ ] Functional default apps: infinit browser, infinit store, Terminal, Settings, Files, infinit Theme, Vibz Music, Calculator and Infinit Security (currently represented by non-clickable preview tiles only).
- [ ] Application permissions and isolation sandbox.
- [ ] Package manager and signed system updates.
- [ ] Live USB session with a read-only/safe-by-default storage policy; the current image only boots the kernel preview and does not mount or install to disks.
- [ ] Safe graphical installer and recovery.
- [ ] PE loader and Win32 compatibility for a tested subset of Windows .exe applications.\n- [ ] Epic Games Store / Fortnite (not supported; depends on graphics, runtime, anti-cheat and publisher support).

The desktop tiles in the current kernel are only a visual preview. They are not functional apps. The current ISO is a bootable development preview, not a complete OS, not a functional app suite, not a safe disk installer and not ready for daily use. The app tiles for Store, Calculator and Infinit Security are visual placeholders, not working applications.

## Product requirements

- Original kernel; no Linux, Windows or BSD kernel.
- Liquid Glass-inspired visual language with infinitOS identity.
- Default apps: infinit browser, infinit store, Terminal, Settings, Files, infinit Theme, Vibz Music, Calculator and Infinit Security.
- Terminal development tools planned: Python, C/C++, LLVM/Clang, Git, CMake, Make, debugging tools and a native editor/IDE. These must be ported and packaged before they can be used.
- Xcode itself is macOS-only and is not a native infinitOS application target.
- Windows .exe support requires a PE loader and Win32 compatibility layer. It will be partial and application-tested, not universal.
- Security goal: defense in depth, least privilege, process isolation, capability-based permissions, signed updates and security testing. No OS can be guaranteed "unhackable".

## Safety and compatibility

The current prototype targets x86-64 PCs with compatible BIOS/UEFI firmware and framebuffer support. It is not guaranteed to boot on all hardware. Test in a virtual machine first. Do not install it on a computer containing important data. There is currently no functioning installer or live environment.

## Build

Pushes to `main` trigger GitHub Actions. Open **Actions → Build infinitOS → latest run → Artifacts → infinitOS-x64-iso**. The workflow validates the ISO contents and BIOS/UEFI boot entries, runs QEMU optical and raw-image (USB-style) boot smoke tests, checks kernel serial output, and publishes a SHA-256 checksum. These virtual tests do not guarantee that every physical PC will boot.

## Compatibility roadmap\n\n- [Task Manager, hardware drivers and gaming compatibility plan](docs/TASK_MANAGER_AND_COMPATIBILITY.md)\n\n## Architecture and security

- [Architecture plan](docs/ARCHITECTURE.md)
- [Security model](docs/SECURITY.md)

## License

Original infinitOS source: MIT. Third-party components retain their own licenses.
