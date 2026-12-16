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
- [x] Static graphical desktop preview.
- [x] Automated ISO build for BIOS/UEFI boot paths.
- [ ] QEMU boot smoke test (added to CI; must pass before claiming it works).
- [ ] CPU exceptions, interrupt descriptor table and timer.
- [ ] Physical and virtual memory managers.
- [ ] Keyboard and mouse input.
- [ ] Scheduler, user mode, processes and system calls.
- [ ] Storage drivers, partitions and filesystems.
- [ ] Network, USB, audio and GPU drivers.
- [ ] Window manager, compositor and functional desktop shell.
- [ ] Real default apps: infinit browser, infinit store, Terminal, Settings, Files, infinit Theme and Vibz Music.
- [ ] Application permissions and isolation sandbox.
- [ ] Package manager and signed system updates.
- [ ] Live USB mode that does not modify internal disks by default.
- [ ] Safe graphical installer and recovery.
- [ ] PE loader and Win32 compatibility for a tested subset of Windows .exe applications.

The desktop tiles in the current kernel are only a visual preview. They are not functional apps. The current ISO is not a complete OS, not a safe disk installer and not ready for daily use.

## Product requirements

- Original kernel; no Linux, Windows or BSD kernel.
- Liquid Glass-inspired visual language with infinitOS identity.
- Default apps: infinit browser, infinit store, Terminal, Settings and Files; plus infinit Theme and Vibz Music.
- Terminal development tools planned: Python, C/C++, LLVM/Clang, Git, CMake, Make, debugging tools and a native editor/IDE. These must be ported and packaged before they can be used.
- Xcode itself is macOS-only and is not a native infinitOS application target.
- Windows .exe support requires a PE loader and Win32 compatibility layer. It will be partial and application-tested, not universal.
- Security goal: defense in depth, least privilege, process isolation, capability-based permissions, signed updates and security testing. No OS can be guaranteed "unhackable".

## Safety and compatibility

The current prototype targets x86-64 PCs with compatible BIOS/UEFI firmware and framebuffer support. It is not guaranteed to boot on all hardware. Test in a virtual machine first. Do not install it on a computer containing important data. There is currently no functioning installer or live environment.

## Build

Pushes to `main` trigger GitHub Actions. Open **Actions → Build infinitOS → latest run → Artifacts → infinitOS-x64-iso**. The workflow now attempts a QEMU boot smoke test and checks the kernel's serial output. A successful compile alone is not proof of hardware compatibility.

## Architecture and security

- [Architecture plan](docs/ARCHITECTURE.md)
- [Security model](docs/SECURITY.md)

## License

Original infinitOS source: MIT. Third-party components retain their own licenses.
