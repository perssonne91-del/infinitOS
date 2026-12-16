# Desktop features: language, menu bar and gaming mode

## Languages
- First supported interface languages: French (fr-FR) and English (en-US).
- A language selector belongs in Settings and in the top-bar quick controls.
- All system-owned strings must use translation keys; do not hardcode visible text in each app.
- Store the selected locale in user settings and apply it without rebooting.
- Provide a safe fallback to English when a translation key is missing.
- Dates, times, number formats and keyboard layouts must follow the selected locale independently.
- The current kernel preview only draws a fixed FR label. There is no settings service, input handling, translation catalog or persistent preferences yet.

## Top menu bar
- Persistent translucent top bar inspired by desktop menu bars, with infinitOS identity, app menus, quick controls and a clock.
- Quick controls planned: language, Wi-Fi/network, sound, battery/power, notifications and Gaming Mode.
- Clock must use the system real-time clock/time service and user-selected 12/24-hour format.
- Current preview draws static menu labels and placeholders (FR, WIFI, SOUND, --:--). They are not interactive and do not report actual device state.

## Gaming Mode
- User can enable/disable Gaming Mode from the top bar quick controls and Settings.
- When enabled: prioritize foreground game processes, reduce background work and nonessential notifications, select a performance-oriented power profile where supported, and expose an on-screen status indicator.
- Never silently overclock hardware, disable security protections, or terminate user apps.
- Provide a clear exit/toggle path and restore normal power/scheduling policies when disabled.
- Gaming Mode must not claim FPS gains until measured on supported hardware.
- Current kernel preview only displays GAME MODE: OFF; no scheduler, power manager, game detection, notification service or functional toggle exists yet.

## Implementation order
1. Add keyboard and pointer input support plus a window/event system.
2. Add locale catalogs and a user settings service; implement FR/EN switching and persistence.
3. Add a real clock/RTC and status providers for network, audio and battery.
4. Implement the quick-controls popover and Gaming Mode state service.
5. Connect Gaming Mode to scheduler and power-management policies, with tests.
6. Add automated tests for missing translations, locale persistence, toggle/restore behavior and security invariants.

Do not describe these features as complete until the controls work on real hardware and tests pass.
