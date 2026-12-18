# Dell Vostro 1500 hardware notes

The Vostro 1500 was sold with several CPU, graphics and wireless configurations. The CPU names T5250, T5270, T5470, T7100, T7300 and T7500 do not identify one unique machine. GeForce 8400M GS and GeForce 8600M GT configurations also exist.

NVIDIA driver support is not universal. The exact PCI vendor/device ID, kernel driver and userspace stack must be checked for the installed card; NVIDIA publishes model-specific [supported-chip lists](https://download.nvidia.com/XFree86/Linux-x86_64/340.96/README/supportedchips.html). Intel 4965AGN wireless hardware uses the legacy `iwlegacy`/`iwl4965` path and may require firmware, as described in the [kernel wireless documentation](https://wireless.docs.kernel.org/en/latest/en/users/drivers/iwlwifi.html). Dell/Broadcom wireless hardware can require a different driver and firmware. No wireless or NVIDIA support is claimed merely because a kernel option exists.

## Get the real hardware report

Boot the live ISO and run:

```sh
hardware-report
```

The report is also printed during init. It contains:

- kernel release and CPU model;
- DMI system and product names;
- PCI vendor/device IDs, class IDs and bound drivers;
- USB vendor/product IDs and bound drivers;
- network interfaces reported by `ip link`.

Send this report with the exact laptop model or the output of `lspci -nn` from the installed system. It is the basis for selecting drivers; do not substitute a generic NVIDIA or wireless driver without checking the IDs and firmware license.

## Installation boundary

The current ISO is still a live preview. It does not install to a disk. A future installer must enumerate the actual target, require explicit confirmation, warn about data loss and be tested against a virtual disk before any physical-disk use.
