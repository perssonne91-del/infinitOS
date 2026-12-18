# infinitOS architecture

## Product boundary

infinitOS is intended to be an independently implemented x86 operating system. Its kernel is not Linux, Windows, or BSD. The CI runner is merely a build host. The current bootloader is Limine; replacing it with an original boot chain is a later milestone and is not claimed complete.

## Target order

1. x64 PC edition (first and only active target).
2. x32 IA-32 edition, as a separate build and test target.
3. Mobile ARM64 edition for explicitly supported phone models only.

## Kernel layers

The kernel is developed as separate subsystems with narrow interfaces:

- Boot protocol: validate bootloader handoff and collect firmware-provided memory, framebuffer and platform information.
- CPU/platform: exception and interrupt handling, descriptor tables, timers and CPU feature discovery.
- Physical memory manager (PMM): manage usable physical page frames; never allocate reserved firmware/device ranges.
- Virtual memory manager (VMM): address spaces, page permissions, kernel/user separation and guarded mappings.
- Heap: kernel dynamic allocation built on the PMM/VMM.
- Scheduler and processes: preemptible tasks, process isolation and controlled system calls.
- Drivers: serial/debug first, then keyboard, mouse, storage, USB, network, audio and graphics.
- VFS and filesystems: common file API, with read-only support before writable disk support.
- Userland: executable loader, runtime, services, desktop shell and applications.

No subsystem is considered complete merely because it has a placeholder or a drawn icon. Each needs tests and documented limitations.

## Desktop and applications

The desktop shell will own windows, input focus, compositor surfaces, app launching, notifications and settings integration. Applications will run as user processes, not as privileged kernel code. The default application set is infinit browser, infinit store, Terminal, Settings, Files, infinit Theme and Vibz Music. Each application becomes a real default only after it can launch and perform its stated core function.

Vibz Music is planned as an application, not as a copied logo or static shortcut. A web/PWA implementation may be an initial route once networking, browser rendering and audio playback exist. The official Vibz artwork must be supplied or obtained from an authorized source.

## Windows compatibility

Windows .exe support is a compatibility project, not a promise that every Windows program will run. The planned sequence is PE/COFF parsing, x86-64 ABI support, process and virtual-memory primitives, a Win32 API subset, then graphics/audio integration. Application compatibility will be tested against a published list. Untrusted Windows programs must run under the same least-privilege sandbox as native apps.

The current host-side loader provides bounded PE32+ mapping, DIR64 relocations and callback-based named/ordinal import resolution. Its tests include execution of a synthetic PE function on the build host. This does not create an infinitOS process, provide Win32, or make an untrusted EXE safe to run; those require the user-mode and isolation milestones above.

## Live USB and installer

The live environment must boot without mounting or modifying internal disks by default. The installer is a separate privileged application. It must enumerate devices, show exact target identity and size, require explicit confirmation before destructive writes, validate the installation, and provide recovery guidance. Until storage drivers, partitioning, filesystems and boot installation are implemented and tested, there is no safe installer and the ISO must not be presented as installable.

## Build quality gates

- Compile with warnings enabled and treat new warnings as defects.
- Run static checks and unit tests for host-testable components.
- Boot the ISO in QEMU and assert the kernel's serial boot markers.
- Keep hardware support claims limited to machines actually tested.
- Preserve build artifacts and report their exact architecture and test status.
