# Run infinitOS in UTM

This guide is for the current **x86-64 development ISO**. It is a bootable preview, not a finished desktop OS.

## On an Apple Silicon Mac (M1/M2/M3/M4)

UTM must **emulate x86_64**. Do not choose Virtualize: Apple Silicon cannot virtualize an x86-64 guest CPU.

1. Download the latest `infinitOS-x64-iso` artifact from the successful [GitHub Actions build](https://github.com/perssonne91-del/infinitOS/actions).
2. Extract the artifact ZIP. Keep `infinitOS.iso` on your Mac.
3. Open UTM and choose **Create a New Virtual Machine**.
4. Choose **Emulate**, then **Other**, and select the **x86_64** architecture.
5. In the VM settings, attach `infinitOS.iso` as a **CD/DVD drive**, enable **Connect**, and keep it first in the boot order. Do not attach it as a hard disk.
6. Assign 2 CPU cores and 1024 MB RAM (you can try 2048 MB if available).
7. Keep the default display device and create the VM.
8. Start the VM. If the boot menu appears, select the infinitOS entry.

Because this is CPU emulation on Apple Silicon, it will be slower than a native ARM64 operating system.

## On an Intel Mac

Create an **Emulate x86_64** VM as above, or use UTM's x86_64 virtualization option if it offers it on your Mac. Attach `infinitOS.iso` as the boot CD/DVD.

## If UTM opens the UEFI Interactive Shell

The shell is firmware fallback, not the infinitOS desktop. The ISO's UEFI boot path has been tested with OVMF; this usually means the VM is not booting the ISO as a CD/DVD.

1. Shut down the VM and open its UTM settings.
2. Remove the ISO from **Hard Disk** if it is listed there.
3. Add `infinitOS.iso` under **CD/DVD**, enable **Connect**, and select it as the first boot device.
4. Use an **Emulate / Other / x86_64** VM rather than a Windows or Standard PC template. Enable UEFI boot if your UTM version exposes that option.
5. Restart the VM. Do not type commands in the UEFI Shell; it is not infinitOS.

The current preview draws a real CMOS date/time in the top bar. Wi-Fi, Bluetooth and battery indicators show **N/A** until their hardware drivers and status providers exist; they are not fake connectivity or charge readings.

## Current limitations

- The ISO is x86-64 only; it is not an ARM64 build.
- The current preview has a framebuffer desktop and a very small PS/2 terminal. Most desktop icons are placeholders.
- The PS/2 mouse supports window dragging, close, minimize, maximize/restore, and right/bottom edge resizing. Application contents are still previews.
- Wi-Fi, Bluetooth, audio, USB input, touchpad, file storage, games, and Windows EXE execution are not yet implemented.
- The GitHub Actions QEMU test checks that the kernel starts and draws its framebuffer. It is not a guarantee that every UTM version or Mac configuration will boot.
- Do not install it to a real disk. Use the ISO as a virtual CD/DVD for now.
