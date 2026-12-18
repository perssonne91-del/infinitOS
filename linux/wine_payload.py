import os
import shutil
import stat
import subprocess
import sys

WINDOWS_FILES = (
    "actxprxy.dll",
    "advapi32.dll",
    "apisetschema.dll",
    "cmd.exe",
    "combase.dll",
    "coml2.dll",
    "conhost.exe",
    "explorer.exe",
    "gdi32.dll",
    "imm32.dll",
    "kernel32.dll",
    "kernelbase.dll",
    "msvcrt.dll",
    "newdev.dll",
    "ntdll.dll",
    "ntoskrnl.exe",
    "ole32.dll",
    "oleaut32.dll",
    "plugplay.exe",
    "propsys.dll",
    "rpcrt4.dll",
    "rpcss.exe",
    "rundll32.exe",
    "sechost.dll",
    "services.exe",
    "setupapi.dll",
    "shcore.dll",
    "shell32.dll",
    "shlwapi.dll",
    "svchost.exe",
    "tzres.dll",
    "ucrtbase.dll",
    "user32.dll",
    "userenv.dll",
    "uxtheme.dll",
    "wevtsvc.dll",
    "win32u.dll",
    "windowscodecs.dll",
    "wineboot.exe",
    "winedevice.exe",
    "winemenubuilder.exe",
    "winewayland.drv",
    "winex11.drv",
    "ws2_32.dll",
    "zlib1.dll",
)

UNIX_FILES = (
    "dnsapi.so",
    "mountmgr.so",
    "nsiproxy.so",
    "ntdll.so",
    "win32u.so",
    "winebth.so",
    "winebus.so",
    "winewayland.so",
    "winex11.so",
    "wineusb.so",
    "ws2_32.so",
)

LIBRARIES = (
    "/lib/x86_64-linux-gnu/libfontconfig.so.1",
    "/lib/x86_64-linux-gnu/libfreetype.so.6",
)


def main():
    if len(sys.argv) != 4:
        raise SystemExit("usage: wine_payload.py ROOT BUILD_DIR INITRAMFS_LIST")
    root, build_dir, list_path = (os.path.abspath(path) for path in sys.argv[1:])
    staging = os.path.join(build_dir, "wine-root")
    shutil.rmtree(staging, ignore_errors=True)
    os.makedirs(staging)

    wine_root = os.environ.get("WINE_ROOT", "/usr/lib/x86_64-linux-gnu/wine")
    wine_bin = os.environ.get("WINE_BIN_DIR", "/usr/lib/wine")
    wine_data = os.environ.get("WINE_DATA_DIR", "/usr/share/wine")
    required = [os.path.join(wine_bin, name) for name in ("wine64", "wineserver", "wineserver64")]
    required += [os.path.join(wine_root, "x86_64-windows", name) for name in WINDOWS_FILES]
    required += [os.path.join(wine_root, "x86_64-unix", name) for name in UNIX_FILES]
    required += list(LIBRARIES)
    for path in required:
        if not os.path.isfile(path):
            raise SystemExit("Wine payload file is missing: " + path)

    mingw = os.environ.get("MINGW_CC", "x86_64-w64-mingw32-gcc")
    test_exe = os.path.join(build_dir, "wine-test.exe")
    subprocess.run(
        [mingw, "-Os", "-s", "-o", test_exe, os.path.join(root, "linux", "wine_test.c")],
        check=True,
    )

    seen = set()

    def copy_path(path, archive_path=None):
        path = os.path.abspath(path)
        archive_path = archive_path or path
        key = (path, archive_path)
        if key in seen:
            return
        if not os.path.lexists(path):
            raise SystemExit("Wine payload path is missing: " + path)
        destination = staging + archive_path
        os.makedirs(os.path.dirname(destination), exist_ok=True)
        if os.path.islink(path):
            target = os.readlink(path)
            os.symlink(target, destination)
            seen.add(key)
            resolved = target if target.startswith("/") else os.path.join(os.path.dirname(path), target)
            if os.path.lexists(resolved):
                copy_path(resolved)
            return
        if not os.path.isfile(path):
            return
        shutil.copy2(path, destination)
        seen.add(key)
        try:
            result = subprocess.run(["ldd", path], capture_output=True, text=True)
        except OSError:
            return
        if result.returncode != 0:
            return
        for line in result.stdout.splitlines():
            if "=>" in line:
                fields = line.split("=>", 1)[1].strip().split()
            else:
                fields = line.strip().split()
            if fields and fields[0].startswith("/") and os.path.lexists(fields[0]):
                copy_path(fields[0])

    for name in ("wine64", "wineserver", "wineserver64"):
        copy_path(os.path.join(wine_bin, name), "/usr/lib/wine/" + name)
    for name in UNIX_FILES:
        copy_path(
            os.path.join(wine_root, "x86_64-unix", name),
            "/usr/lib/x86_64-linux-gnu/wine/x86_64-unix/" + name,
        )
    for name in WINDOWS_FILES:
        copy_path(
            os.path.join(wine_root, "x86_64-windows", name),
            "/usr/lib/x86_64-linux-gnu/wine/x86_64-windows/" + name,
        )
    for path in LIBRARIES:
        copy_path(path)
    for base, dirs, files in os.walk(os.path.join(wine_data, "nls")):
        dirs.sort()
        for name in sorted(files):
            source = os.path.join(base, name)
            archive = "/usr/share/wine/nls/" + os.path.relpath(source, os.path.join(wine_data, "nls"))
            copy_path(source, archive)
    copy_path(os.path.join(wine_data, "wine.inf"), "/usr/share/wine/wine.inf")
    copy_path("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")
    copy_path(os.path.join(root, "linux", "wine-fonts.conf"), "/etc/fonts/fonts.conf")
    copyright = "/usr/share/doc/libwine/copyright"
    if os.path.isfile(copyright):
        copy_path(copyright)
    copy_path(test_exe, "/wine-test.exe")

    prefix = staging + "/root/.wine"
    os.makedirs(prefix + "/dosdevices", exist_ok=True)
    os.makedirs(prefix + "/drive_c/windows/temp", exist_ok=True)
    os.makedirs(prefix + "/drive_c/users", exist_ok=True)
    os.symlink("../drive_c", prefix + "/dosdevices/c:")
    os.symlink("/", prefix + "/dosdevices/z:")
    os.symlink("/usr/lib/x86_64-linux-gnu/wine/x86_64-windows", prefix + "/drive_c/windows/system32")
    os.makedirs(staging + "/bin", exist_ok=True)
    os.symlink("/usr/lib/wine/wine64", staging + "/bin/wine")
    os.symlink("/usr/lib/wine/wine64", staging + "/bin/wine64")

    existing = set()
    with open(list_path) as source:
        for line in source:
            fields = line.split()
            if fields and fields[0] in ("file", "dir", "slink", "nod"):
                existing.add(fields[1])
    entries = []

    def add_entry(entry, archive_path):
        if archive_path not in existing:
            entries.append(entry)
            existing.add(archive_path)

    add_entry("nod /dev/ptmx 0666 0 0 c 5 2", "/dev/ptmx")
    for path in ("/dev/shm", "/dev/pts"):
        add_entry(f"dir {path} 0755 0 0", path)

    for base, dirs, files in os.walk(staging):
        dirs.sort()
        files.sort()
        relative_base = os.path.relpath(base, staging)
        if relative_base == ".":
            relative_base = ""
        for name in list(dirs):
            path = os.path.join(base, name)
            relative = os.path.join(relative_base, name) if relative_base else name
            archive_path = "/" + relative
            if any(character.isspace() for character in archive_path):
                raise SystemExit("initramfs paths cannot contain whitespace: " + archive_path)
            if os.path.islink(path):
                add_entry(f"slink {archive_path} {os.readlink(path)} 0777 0 0", archive_path)
                dirs.remove(name)
            else:
                mode = stat.S_IMODE(os.stat(path).st_mode)
                add_entry(f"dir {archive_path} {mode:04o} 0 0", archive_path)
        for name in files:
            path = os.path.join(base, name)
            relative = os.path.join(relative_base, name) if relative_base else name
            archive_path = "/" + relative
            if any(character.isspace() for character in archive_path):
                raise SystemExit("initramfs paths cannot contain whitespace: " + archive_path)
            if os.path.islink(path):
                add_entry(f"slink {archive_path} {os.readlink(path)} 0777 0 0", archive_path)
            elif os.path.isfile(path):
                mode = stat.S_IMODE(os.stat(path).st_mode)
                add_entry(f"file {archive_path} {path} {mode:04o} 0 0", archive_path)

    with open(list_path, "a") as output:
        if entries:
            output.write("\n".join(entries) + "\n")
    print(f"Wine payload: {len(seen)} payload paths, {len(entries)} initramfs entries")


if __name__ == "__main__":
    main()
