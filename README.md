# infinitOS

**An independent operating-system project. Active target: infinitOS x64.**

infinitOS is an original kernel project. It does not use the Linux, Windows or BSD kernel. The current boot stage uses Limine as a third-party bootloader; Limine is not the OS kernel. GitHub Actions uses Ubuntu only as a build machine.

## Editions and order

1. **infinitOS x64** — first development target for compatible Intel/AMD x86-64 PCs.
2. **infinitOS x32** — separate IA-32 build after the x64 foundation is stable. Some, but not all, Intel Atom processors support 32-bit-only operation.
3. **infinitOS Mobile** — future ARM64 custom Android ROM for selected phones, not a rewritten mobile kernel.

## Current implementation status

- [x] Freestanding x86-64 C kernel entry and Limine framebuffer request.
- [x] Animated Liquid Glass desktop preview with nine default-app tiles.
- [x] Double-buffered framebuffer presentation, PS/2 input and CMOS date/time.
- [x] Basic single-window controls: drag, close, minimize, maximize/restore and right/bottom edge resizing.
- [x] Kernel-hosted graphical Terminal preview with PS/2 input and real parsing for `HELP`, `ABOUT`, `VERSION`, `ECHO`, `DATE`, `TIME`, `CLEAR` and `EXIT`.
- [x] BIOS/UEFI ISO build and QEMU boot smoke tests.
- [x] Initial host-side PE32+ AMD64 file inspector with bounds/alignment validation and unit tests.
- [ ] PE image mapping, relocations, imports, dynamic linking and executable process launch.
- [ ] Win32 API/runtime compatibility; Windows applications and games are not yet runnable.
- [ ] CPU exceptions, IDT, timer and safe diagnostics.
- [ ] Physical/virtual memory managers, heap and kernel/user separation.
- [ ] USB keyboard, mouse/touchpad, PCI, USB and device drivers.
- [ ] Scheduler, threads, processes, system calls and IPC.
- [ ] Task Manager backed by real process and device telemetry.
- [ ] Storage drivers, partitions, VFS and filesystems.
- [ ] Ethernet, selected Wi-Fi chipsets, Bluetooth, audio and accelerated graphics.
- [ ] Advanced window manager, multiple windows and user-process applications.
- [ ] French/English settings, real status indicators and Gaming Mode.
- [ ] Application permissions, sandbox, signed packages and secure updates.
- [ ] Verified Secure Boot chain with key enrollment, signature verification and recovery.
- [ ] Safe live USB and graphical installer.
- [ ] x32 and selected-device Mobile editions.

Eight desktop tiles remain visual placeholders. Terminal is a kernel-hosted preview with real input and command parsing, not a user process or POSIX shell. The current ISO is a development preview, not a complete OS, safe installer or daily-use system.

## Windows .exe compatibility

The first real code milestone is a defensive PE32+ AMD64 inspector in `src/compat/pe64.c`, with tests in `tests/pe64_test.c`. It validates DOS/PE signatures, AMD64 architecture, PE32+ headers, section-table bounds, alignment and section ranges. **It does not map, load or execute an EXE.** Execution requires virtual memory, isolated processes, an x86-64 user ABI, relocations, imports, runtime libraries and a Win32 compatibility layer. Compatibility will be incremental and application-tested, never universal by assumption. Epic Games Store/Fortnite are not supported; anti-cheat and publisher support are independent blockers.

## Security and Secure Boot

Secure Boot is a required release goal, not a currently available feature. It must verify the complete boot chain and signed system components using an explicitly managed trust key, with a documented recovery/key-enrollment path. Until that is implemented and tested on real UEFI hardware, infinitOS must report verified boot as unavailable. No OS can honestly be guaranteed "unhackable".

## Build

Pushes to `main` trigger GitHub Actions. The workflow runs PE64, PMM/VMM and terminal-state unit tests, builds the ISO, checks BIOS/UEFI boot entries, smoke-tests QEMU boot and uploads the ISO with its SHA-256 checksum. QEMU tests do not guarantee that every physical PC will boot.

## Engineering plans

- [Architecture](docs/ARCHITECTURE.md)
- [Security model](docs/SECURITY.md)
- [Task Manager, hardware and gaming compatibility](docs/TASK_MANAGER_AND_COMPATIBILITY.md)
- [Desktop language, top bar and Gaming Mode](docs/DESKTOP_FEATURES.md)
- [Run infinitOS in UTM](docs/UTM.md)

## License

Original infinitOS source: MIT. Third-party components retain their own licenses.
