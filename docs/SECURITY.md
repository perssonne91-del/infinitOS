# infinitOS security model (target design)

## Security statement

No operating system can honestly be described as unhackable. infinitOS aims for defense in depth, least privilege, memory safety where practical, careful review, repeatable builds, security updates and public vulnerability handling.

## Required boundaries

1. Kernel/user separation: applications must not execute with kernel privileges.
2. Process isolation: separate virtual address spaces and controlled system calls.
3. Capability-based access: a process receives only explicit handles/permissions for files, devices, network and other services.
4. Default-deny application permissions: no silent access to microphone, camera, files outside granted locations, or raw devices.
5. Sandboxing: native and Windows-compatible apps use the same policy boundary. A sandbox is not a substitute for kernel hardening.
6. Secure boot path: verify boot components and signed system updates when the boot chain supports it. Until then, clearly report that verified boot is unavailable.
7. Update security: signed metadata and packages, rollback protection where feasible, and a recovery path.
8. Auditability: reproducible build goals, dependency inventory, code review and security tests.

## Installer safety

The live USB must not auto-mount internal volumes read-write. Installation must show the selected disk model, capacity and identifier, explain that data will be erased or repartitioned, and require a second explicit confirmation. Abort safely on ambiguous device identity or failed writes.

## Implementation order

- Establish CPU exception handling and safe diagnostics.
- Implement physical and virtual memory management with permission checks.
- Add process isolation and a minimal syscall boundary.
- Add capability-based resource access and per-app permission prompts.
- Add package/update signature verification.
- Add fuzzing, negative tests and independent review before making security claims.

## Current status (honest)

The Linux preview provides kernel/user separation, virtual memory, processes and several device drivers through Linux. Its initramfs currently starts a root BusyBox shell for development; that shell is not an application sandbox. The optional Wine payload also runs with the init process's root privileges and is not a security boundary; do not run untrusted Windows executables in this preview. The custom infinitOS per-app permission system, capability boundary, package manager, secure updates, signed boot chain and verified Secure Boot are not implemented. Linux's presence does not make the preview secure for daily use or make the custom security goals complete. See [WINE.md](WINE.md) for the compatibility limits.
