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

The current prototype is a freestanding x86-64 kernel that requests a framebuffer and draws a static preview. It does not yet have process isolation, user mode, a memory manager, disk drivers, a package manager, a secure update system, or a functioning application sandbox. None of the security goals above should be interpreted as already implemented.
