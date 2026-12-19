# Desktop features: language, menu bar and gaming mode

## Languages
- First supported interface languages: French (fr-FR) and English (en-US).
- The language selector belongs exclusively in Settings (Settings > Language); it must not appear in the top menu bar or quick controls.
- All system-owned strings must use translation keys; do not hardcode visible text in each app.
- Store the selected locale in user settings and apply it without rebooting.
- Provide a safe fallback to English when a translation key is missing.
- Dates, times, number formats and keyboard layouts must follow the selected locale independently.
- The current kernel preview has no language selector, settings service, translation catalog or persistent preferences yet. PS/2 keyboard and mouse input exists; USB HID and I2C-HID input are not implemented.

## Top menu bar
- Persistent translucent top bar inspired by desktop menu bars, with infinitOS identity, app menus, system quick controls and a clock.
- Quick controls planned: Wi-Fi/network, sound, battery/power, notifications and Gaming Mode. Do not put a language selector or language shortcut here.
- Clock must use the system real-time clock/time service and user-selected 12/24-hour format.
- The current preview draws a translucent top bar, animated wallpaper, rounded glass panels, a dock, a real CMOS date/time and explicit **N/A** status labels for Wi-Fi, Bluetooth and battery. Menu labels are visual placeholders; those status labels do not report fabricated device state because the corresponding drivers and status providers are not implemented yet.

## Liquid Glass rendering
- Rounded panels use alpha-blended tint, shadows and highlights so the animated wallpaper remains visible through the glass.
- The framebuffer is double-buffered for 32-bit displays up to 1920x1080; larger displays use direct drawing.
- This is a software compositing preview, not a GPU blur or a complete window compositor. Animation and pointer responsiveness depend on the framebuffer and PS/2 hardware.

## Window controls
- The PS/2 mouse can open an app from a desktop tile, the side bar or the dock.
- The title bar supports dragging, close, minimize, and maximize/restore buttons.
- A maximized window fills the desktop below the top bar; activating restore returns to its previous geometry.
- The right and bottom edges, including the bottom-right corner, resize the window with a 280x180 minimum when the display allows it.
- Only one application window is managed at a time. Other application contents remain previews; these window controls do not make the apps, audio, MP3 playback, network services or Windows compatibility functional.

## Terminal
- The Terminal tile opens a graphical, kernel-hosted terminal and routes PS/2 keyboard input while it is active.
- Implemented commands: `HELP`, `ABOUT`, `VERSION`, `ECHO`, `DATE`, `TIME`, `CLEAR` and `EXIT`.
- `DATE` and `TIME` use the real CMOS RTC and report `N/A` when it is unavailable.
- The F1 recovery terminal remains available and shares the same bounded input state.
- This is not a POSIX shell, a user process, a filesystem interface or an isolated application environment.

## Gaming Mode
- User can enable/disable Gaming Mode from the top bar quick controls and Settings.
- When enabled: prioritize foreground game processes, reduce background work and nonessential notifications, select a performance-oriented power profile where supported, and expose an on-screen status indicator.
- Never silently overclock hardware, disable security protections, or terminate user apps.
- Provide a clear exit/toggle path and restore normal power/scheduling policies when disabled.
- Gaming Mode must not claim FPS gains until measured on supported hardware.
- The current kernel preview has no functional Gaming Mode toggle, status indicator, scheduler, power manager, game detection or notification service yet.

## Implementation order
1. Add keyboard and pointer input support plus a window/event system.
2. Add locale catalogs and a user settings service; implement FR/EN switching only through Settings and persist the choice.
3. Add a real clock/RTC and status providers for network, audio and battery.
4. Implement the quick-controls popover and Gaming Mode state service.
5. Connect Gaming Mode to scheduler and power-management policies, with tests.
6. Add automated tests for missing translations, locale persistence, toggle/restore behavior and security invariants.

Do not describe these features as complete until the controls work on real hardware and tests pass.
