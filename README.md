# infinitOS

**An independent, gaming-focused and security-first operating system.**

infinitOS is a new OS project. Its kernel is written from scratch and does not use Linux, Windows, BSD, or another OS kernel as its base.

> **Current status: early development.** The first milestone is a bootable x86-64 kernel skeleton. This is not yet a daily-use OS and does not yet run Windows applications or games.

## Principles

- **Own kernel:** independent kernel, memory manager, scheduler, process model and drivers.
- **No Linux kernel:** Linux is not used as the OS kernel or as a source-code base.
- **Security by default:** applications should receive only explicitly granted capabilities. Untrusted apps will eventually run in isolated user processes with separate address spaces and restricted system calls—not ordinary virtual machines.
- **Gaming performance:** native graphics drivers, low-latency scheduling, efficient memory and I/O, and direct hardware support where safe.
- **Windows compatibility:** a planned PE executable loader and independently implemented Win32 compatibility layer. Compatibility will be incremental; it will not be assumed that every .exe or game works.

## Important technical distinction

A bootable computer still needs firmware and a boot mechanism. This project uses the Limine bootloader as a boot-stage component; Limine is **not** the OS kernel. The kernel itself is built from this repository's source. The GitHub Actions runner uses Ubuntu as a build machine only; the resulting OS image does not contain Ubuntu or Linux.

## Build

Pushes to `main` trigger the GitHub Actions workflow. It builds a bootable x86-64 ISO and publishes it as an Actions artifact named `infinitOS-iso`.

For local development, the build needs Clang, LLD, Make, Git, xorriso and the Limine bootloader tools.

## Roadmap

1. [x] Repository and automated ISO build pipeline.
2. [ ] Bootable x86-64 kernel entry and serial diagnostics.
3. [ ] GDT/IDT, interrupt handling, physical and virtual memory.
4. [ ] Preemptive scheduler and isolated user processes.
5. [ ] Capability-based permissions and application sandbox.
6. [ ] Storage, USB, input and networking drivers.
7. [ ] Framebuffer compositor and graphics stack.
8. [ ] GPU drivers and gaming performance work.
9. [ ] PE loader and Win32 compatibility layer for .exe software.
10. [ ] Signed applications, secure updates and measured boot.

## Security promise

Security is a design goal, not a claim that this early prototype is already secure. Do not install it on a machine containing important data. Test it in a disposable virtual machine first.

## License

MIT for the original infinitOS source in this repository. Third-party boot components retain their own licenses.
