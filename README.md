# infinitOS

**An independent operating system project with planned x64 and x32 editions.**

infinitOS is an original kernel project. It does not use the Linux, Windows or BSD kernel. The current boot stage uses Limine as a bootloader; Limine is not the OS kernel. GitHub Actions uses Ubuntu only as a build machine.

## Planned editions

infinitOS will have two clearly separated editions, with the architecture printed in the download name, boot screen and installer:

- **infinitOS x64** — for compatible Intel/AMD x86-64 processors. This is the first development target.
- **infinitOS x32** — a separate 32-bit IA-32 build intended for compatible older PCs, including some Intel Atom models.
- **infinitOS Mobile (future)** — a separate ARM64 edition for selected Android phones. This is a long-term goal and will require device-specific boot support, hardware drivers, and an unlockable bootloader. It will not be installable on every Android phone.

The x32 edition is a separate project milestone, not a mode that can be enabled in the x64 ISO. The future Mobile edition will also be a separate ARM64 port, not the PC ISO copied onto a phone. It will need its own 32-bit kernel build, boot configuration, memory limits and hardware testing. Not every Intel Atom is 32-bit: some Atom models support x86-64, so compatibility will be checked by the exact processor model. The x32 edition will be attempted after the x64 foundation is stable.

## Current milestone

- [x] Automated x86-64 bootable ISO build (BIOS + UEFI boot entries).
- [x] Freestanding C kernel entry.
- [x] Limine framebuffer request and first graphical desktop prototype.
- [ ] Keyboard and mouse input.
- [ ] Default desktop apps: infinit browser, infinit store, Terminal, Settings and Files.
- [ ] Liquid Glass-inspired desktop shell, window manager and app launcher.
- [ ] Memory manager, interrupts and scheduler.
- [ ] User processes and capability-based application sandbox.
- [ ] Storage, USB, network and audio drivers.
- [ ] Native GPU drivers and gaming stack.
- [ ] PE loader and Win32 compatibility for Windows .exe applications.
- [ ] Installer, disk partitioning, recovery and signed updates.
- [ ] Future infinitOS Mobile ARM64 port for selected Android phone models (separate project after the PC editions).

## Default applications and visual identity

The planned standard desktop includes these built-in applications, installed by default:

- **infinit browser** — the system web browser.
- **infinit store** — the official application catalogue and installer.
- **Terminal** — command-line access for advanced users.
- **Settings** — system, display, network, privacy and account preferences.
- **Files** — the file manager.

The obscured app in the supplied reference image is intentionally not included. The desktop visual direction is **Liquid Glass-inspired**: translucent-looking surfaces, soft highlights, rounded cards, layered depth and restrained blue accents. This is an original infinitOS design language, not an Apple interface copy.

At this stage these entries are a design and default-app specification. The current kernel prototype only draws their visual tiles; the browser, store, terminal shell, settings panels and file manager are not yet functional applications.

## Desktop preview

The current kernel draws a simple desktop directly to the firmware-provided 32-bit RGB framebuffer. It is a visual prototype, not yet a complete graphical environment: there are no working windows, app launcher, keyboard/mouse handling or settings yet.

## Build and download

Every push to `main` triggers GitHub Actions. Open **Actions → Build infinitOS → latest successful run → Artifacts → infinitOS-iso** to download the ISO. Artifacts are retained for 14 days.

## Compatibility and safety

The current implementation targets x86-64 Intel/AMD PCs with BIOS or UEFI firmware and a compatible framebuffer. The planned x32 edition will target only IA-32-capable processors and compatible firmware; it is not implemented yet. It is not guaranteed to boot on every PC. Test in a virtual machine first; do not install this early prototype on a computer containing important data. It is not yet a disk installer or a daily-use OS.

## License

Original infinitOS source: MIT. Third-party components retain their own licenses.
