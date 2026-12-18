# Run the Linux preview in UTM

This guide is for the Linux-based x86-64 development ISO. It is a live text-console preview, not a finished desktop OS.

## On an Apple Silicon Mac (M1/M2/M3/M4)

UTM must **emulate x86_64**. Do not choose Virtualize: Apple Silicon cannot virtualize an x86-64 guest CPU.

1. Download the `infinitOS-linux-x64-iso` artifact from a successful GitHub Actions build and extract it.
2. Create a new virtual machine with **Emulate**, **Other**, and **x86_64**.
3. Attach `infinitOS.iso` as a **CD/DVD** drive, enable **Connect**, and keep it first in the boot order. Do not attach it as a hard disk.
4. Assign 2 CPU cores and 2048 MB RAM, especially when using the optional Wine payload.
5. Keep the default display device and start the VM.

Because this is CPU emulation on Apple Silicon, it can be slower than a native ARM64 system.

## On an Intel Mac

Create an **Emulate x86_64** VM as above, or use a supported x86_64 virtualization option. Attach the ISO as a boot CD/DVD.

## Boot entries

- **infinitOS Linux** starts the BusyBox shell directly.
- **infinitOS Linux (self-test)** runs the real `/proc`, `/sys`, `/dev` and process checks before starting the shell.

Limine shows the original `infinitOS / beyond limit` splash while booting. The serial console is available at 115200 baud. After boot, the graphical console is a Linux text console; Liquid Glass is not part of this branch.

## If UTM opens the UEFI Interactive Shell

The shell is firmware fallback, not infinitOS. Check that the ISO is attached as a connected CD/DVD and is first in the boot order. Use an x86_64 emulation VM and enable UEFI boot if your UTM version exposes that option.

## Current limitations

- No disk installation or persistent system storage.
- No Liquid Glass interface or graphical applications. General Windows `.exe` support is not implemented; only the optional x86-64 PE32+ Wine file-I/O milestone is tested.
- No user-facing Wi-Fi, Bluetooth or audio service.
- Kernel driver availability depends on the exact virtual or physical device.
- Do not install this preview to a real disk.
