# Keyboard Hold

Flipper Zero app that lets you toggle USB HID keyboard keys/modifiers **held down**
persistently — unlike the stock "Remote" app, which only holds a key for as long as
you keep the physical D-pad button pressed.

Useful for things like auto-run/anti-idle in games (hold `W`), holding a modifier
combo (`Ctrl`+`Shift`+something else typed separately), or any case where a key
needs to stay asserted on the connected computer without you babysitting a button.

## Controls (on device)
- **UP / DOWN**: Move the selection cursor through the key list (hold for repeat-scroll).
- **OK (short)**: Toggle hold on the selected key — presses it once and leaves it
  asserted in the USB HID report, or releases it if already held.
- **BACK**: Exit the app. Any keys still held are released automatically on exit.

The header shows live USB HID connection state (`USB` once a host has enumerated
the device, `...` while waiting).

## Key list (v1)
`W A S D`, `Space`, `Enter`, `Tab`, `Esc`, `Shift`, `Ctrl`, `Alt`, arrow keys.
Add more by extending the `key_defs[]` table in `keyboard_input.c` — any
`HID_KEYBOARD_*` usage code or `KEY_MOD_*` modifier bit from `furi_hal_usb_hid.h`
works with no other code changes.

## Build (Windows / PowerShell)
1. Install ufbt (one time):
   ```
   pip install ufbt
   ```
2. In this directory:
   ```
   ufbt
   ```
   or for a rapid dev loop:
   ```
   ufbt launch   # builds + installs + runs on connected Flipper (USB)
   ```

First build downloads the toolchain/SDK (can take a few minutes).

## Install Manually
- Copy the produced `.fap` (e.g. `dist/keyboard_input.fap` after `ufbt`) to your
  Flipper's SD card at: `/ext/apps/USB/keyboard_input.fap`
- On the Flipper: Apps → USB → Keyboard Hold

## Safety notes
- The app claims the USB port as a HID keyboard on launch and restores whatever
  USB mode was active before on exit.
- All held keys are force-released (`furi_hal_hid_kb_release_all`) when the app
  closes, so nothing stays stuck pressed on the target computer.
- Only use this against computers you own or are authorized to test — a Flipper
  emulating a held-down keyboard key is real input to whatever it's plugged into.

## Future / Polish Ideas (not in v1)
- BLE HID transport as an alternative to USB (same pattern as the stock Remote app).
- On-screen full keyboard grid instead of a curated list.
- Persist which keys were held across app restarts.
