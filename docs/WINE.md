# Wine compatibility milestone

## Current scope

The optional `INFINITOS_WINE=1` build includes a curated x86-64 Wine payload and a real PE32+ test program. The test program calls Win32 `CreateFileA` and `WriteFile` to write `INFINITOS_WINE_EXEC_OK` to `Z:\tmp\infinitos-wine-result.txt`. The init script checks the loader exit status and reads that file back before printing `INFINITOS_WINE_TEST_OK`.

This proves real x86-64 PE/Win32 execution with file I/O in the infinitOS initramfs. It does not prove compatibility with every `.exe`, 32-bit applications, GUI applications or games.

## Build

Install Wine x86-64, its `libwine` files, MinGW-w64 and DejaVu fonts in addition to the normal build dependencies. On Debian/Ubuntu:

```sh
sudo apt-get install wine64 libwine gcc-mingw-w64-x86-64 fonts-dejavu-core
INFINITOS_WINE=1 INFINITOS_TEST=1 make iso
```

The normal `make iso` build does not include Wine. `linux/wine_payload.py` selects the required Wine files, follows shared-library dependencies with `ldd`, and generates the initramfs entries. `WINE_ROOT`, `WINE_BIN_DIR`, `WINE_DATA_DIR` and `MINGW_CC` can override the host locations.

The initramfs includes an empty Wine prefix. It is writable for the live session, but the ISO does not provide persistent Wine storage.

## Verification

The GitHub Actions workflow builds with `INFINITOS_WINE=1` and requires these markers in both BIOS and UEFI QEMU boots:

- `INFINITOS_WINE_LOADER_RC=0`;
- `INFINITOS_WINE_EXEC_OK`, read from the file written by the Windows program;
- `INFINITOS_WINE_TEST_OK`;
- `INFINITOS_REAL_TEST_OK` for the existing Linux checks.

`linux/qemu_smoke.sh` accepts `QEMU_SMOKE_ATTEMPTS` to allow slower CI runners. A successful test does not establish support for physical hardware or every UTM configuration.

## Security and compatibility limits

Wine applications currently inherit the init process's root privileges. The custom infinitOS per-application sandbox is not implemented, so untrusted Windows executables must not be run in this preview. There is no per-app file, network, device or capability isolation yet.

The payload is a compatibility milestone, not a Windows compatibility promise. Graphics, audio, installers, games, 32-bit PE files and most application-specific APIs remain untested or unsupported. Wine retains its LGPL license; the payload includes the distribution copyright notice when available and points to [winehq.org](https://www.winehq.org).
