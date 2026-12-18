# Desktop features roadmap

## Current status

The Linux preview provides a real text console and BusyBox shell. It does not provide the Liquid Glass desktop, window compositor, app launcher, media bar or graphical settings. The former custom-kernel desktop experiments are not part of this branch.

## Top menu bar and quick controls

Planned controls include network, sound, battery/power, notifications and Gaming Mode. A language selector belongs in Settings, not in the top bar. Wi-Fi, Bluetooth, battery and audio must show unavailable until real drivers and status providers exist; they must not display fabricated values.

The clock must come from a real system time service and follow the selected locale.

## Window manager

Planned features include draggable and resizable windows, minimize, maximize/restore, close, focus handling and multiple application processes. These controls must operate on real window surfaces, not just drawn rectangles.

## Gaming Mode

Gaming Mode is a future settings and scheduler feature. It must not silently overclock hardware, disable security protections or terminate applications. Performance claims require measurements on supported hardware.

## Implementation order

1. Add a real display server or compositor and input routing.
2. Add locale catalogs and a persistent Settings service.
3. Add real clock, network, audio and battery status providers.
4. Implement the quick-controls popover and Gaming Mode state service.
5. Add automated tests for translations, persistence, device absence and security invariants.

Do not describe a desktop feature as complete until it works in the Linux user space and has tests.
