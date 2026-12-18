# Task Manager, hardware support and gaming compatibility roadmap

This document is an engineering plan, not a claim that these features already work.

## Task Manager (Gestionnaire des tâches)

The Task Manager is a first-class user application. It must run in user mode and obtain information through documented kernel/system-service APIs; it must never read arbitrary kernel memory.

### Initial UI and functions
- Processes view: process name, PID, state, user, CPU time/usage, memory working set, and application identity.
- Performance view: CPU load and per-core history, memory totals/usage, storage activity, network throughput, and GPU metrics only when the relevant driver exposes reliable counters.
- Applications view: foreground apps, background services, responsiveness, and permission status.
- Actions: request graceful close; force-terminate only with permission and clear warning; protect essential system services from accidental termination.
- Refresh rates must be bounded and configurable to avoid the monitor itself consuming excessive CPU.
- Display "unavailable" rather than fabricated values when a metric or driver is missing.

### Dependencies
1. CPU exception/interrupt handling and a monotonic timer.
2. Physical and virtual memory managers, kernel heap and safe accounting.
3. Scheduler, threads, process IDs, user/kernel separation and system calls.
4. Process lifecycle, IPC and application/service registry.
5. Per-process CPU accounting and memory statistics.
6. Storage/network/GPU driver telemetry APIs.
7. Window manager, input and desktop app launcher.

Until these dependencies exist, the Task Manager must be shown as planned, not as a working app.

## Hardware support strategy

"Compatible with everything" is not a realistic engineering promise. Hardware support depends on exact controller/chipset IDs, firmware interfaces, driver quality and testing. infinitOS will publish a tested hardware compatibility list and report unsupported devices honestly.

### Driver milestones
1. Platform discovery: ACPI tables, PCI/PCIe enumeration, CPU feature detection, interrupt routing and timer.
2. Input: USB HID keyboard/mouse, then I2C-HID and common touchpads; PS/2 fallback where useful. Touchpad gestures require a pointer/input stack.
3. Storage: AHCI SATA, NVMe and USB mass storage; begin read-only, then add safe writes and filesystem checks.
4. Network: Ethernet first for a small documented set of PCI IDs; Wi-Fi later by chipset family and legally redistributable firmware. Add TCP/IP, DHCP, DNS and TLS before browser/store networking.
5. Bluetooth: HCI transport (USB/UART), controller firmware where licensed, pairing and permission service. Bluetooth is separate from Wi-Fi and not automatic.
6. Audio: device enumeration, codec/controller drivers and an audio server with per-app routing.
7. Graphics: framebuffer remains the fallback; add a documented 2D/3D driver interface, GPU memory management, command submission, synchronization and tested drivers per GPU family. Hardware acceleration cannot be assumed from a framebuffer.
8. Power and thermal: ACPI power states, battery telemetry, thermal limits and safe power profiles.

Do not ship random proprietary firmware or kernel drivers without checking their redistribution licence and security implications.

## Gaming and Windows application compatibility

The optional Wine build provides a real x86-64 PE32+ execution milestone with Win32 file I/O. It is not a Windows game compatibility layer and does not prove support for installers, graphics, audio or games.

A standalone OS cannot become compatible with every Windows game simply by adding an .exe launcher. The complete work remains layered and must be tested:
1. PE executable loader, x86-64 ABI, process/address-space support and dynamic linking.
2. Win32 API compatibility subset (files, threads, synchronization, memory, windows, input and timing).
3. Graphics translation/runtime, shader support, audio and controller APIs.
4. Installer/runtime compatibility and per-game profiles.
5. Anti-cheat and DRM support only when the game publisher/vendor explicitly supports the OS/runtime combination.

Epic Games Store and Fortnite are not currently supported. Their launchers, graphics requirements, anti-cheat, DRM and publisher policies can each block execution. Do not promise Fortnite compatibility or bypass anti-cheat. Test only through officially supported configurations and comply with Epic's requirements.

A practical early gaming path may be native/open games and cloud gaming through a supported browser once networking, graphics and audio work. That is not equivalent to native Fortnite support.

## Security gates

- No daily-use claim before kernel/user separation, memory protection, process isolation and syscall validation.
- Default-deny capabilities for files, network, audio, Bluetooth and devices.
- Signed packages and updates, rollback/recovery plan, dependency inventory and vulnerability reporting.
- Secure boot only when the complete boot chain and key management are implemented and tested.
- Gaming mode may adjust scheduling/power policies but must never disable isolation, signature checks or anti-cheat protections.
- The Task Manager may request termination through a privileged service, but cannot arbitrarily kill protected system processes.

## Development order

1. CPU exceptions, IDT, timer and serial diagnostics.
2. Physical/virtual memory managers and kernel heap.
3. Keyboard/pointer input, PCI enumeration and basic device model.
4. Scheduler, user mode, processes, syscalls and IPC.
5. Task Manager data APIs and first usable Task Manager.
6. Storage, VFS and read-only filesystem; then safe writes.
7. Ethernet and network stack; then selected Wi-Fi chipsets and Bluetooth.
8. Window manager, desktop shell, settings and functional applications.
9. Audio and graphics acceleration on a limited, tested hardware matrix.
10. Native games, then incremental Windows compatibility.
11. Evaluate Epic/Fortnite only after the above foundations and publisher/anti-cheat compatibility are established.

Every milestone needs unit tests, QEMU tests where possible, hardware tests on named devices, and clear release notes. Do not call a feature complete because a mock screen or menu entry exists.
