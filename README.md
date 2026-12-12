# Bass Delight (`resona_box_modern`)

**Version `1.1.0`** — A modern, high-contrast Box App built from scratch for the **Resona Box** 1.7-inch (`320×172` RGB565) display.  
Built on **Resona Platform API v1** (`resona/platform.h`), freestanding C11, **zero heap allocations**, and **GPL-3.0** licensed.

Designed for standing-height legibility on a live bass pedalboard, zero-lag two-knob control without menu diving, and full two-way MIDI remote sync (Global EQ SysEx + BLE-MIDI Program Change / CC) with external controllers such as **RESONA//DECK**.

---

## Differences vs. the Original Factory Box App

| Area | Original Factory Box App | Bass Delight (`resona_box_modern`) |
| --- | --- | --- |
| **Bootup Splash Screen** | Jumps straight into the default UI with no custom identity. | Animated **Bass Delight** bootup splash (`1.6s`, instant-dismiss on any knob input) with a rounded bezel frame, 4-string bass motif, pulsing 7-bar sub-bass spectrum, glowing progress sweep, and live version badge (`V1.1.0`). |
| **Typography & Readability** | Uses small scale-1 (`5×7`) labels across dense cards and lists, which can be hard to read from standing height on the 1.7" screen. | **Zero scale-1 text anywhere** — minimum scale-2 (`14px` tall), with `21–28px` hero numerals and automatic 2-line word-wrapping (or scale-3 for short names) for preset titles. |
| **Preset Header & Rounded Glass Corners** | Separate preset badge and title with sharp corners that can clip slightly on the physical display's rounded glass corners. | **Unified rounded preset card** (`r=12`) combining the hero preset number (`01`–`50`) and 2-line preset name inside a single pill with circular corners that match the physical bezel. |
| **Preset Browse Readability** | Browse/edit tint can reduce contrast against colored text. | Keeps the amber browse border & subtle tint while rendering both the preset number and preset name in **crisp white** (`COL_INK`) for instant legibility. |
| **Input / Output Level Meters** | Horizontal meter strip taking vertical space below the preset header. | **Slim 4px vertical edge meters** tucked at the far left (**OUTPUT**, `x=2`) and far right (**INPUT**, `x=314`) with smooth peak-hold decay, freeing vertical room for a larger header and preset name. |
| **Signal Chain Presentation** | Compact multi-block chain strip where active model names and states are cramped. | **Single-block focus carousel** on Home with `< >` arrows, active model name, power status, and bottom chain-position dots. Each engine has a distinct, high-contrast color identity: **GATE** (Emerald), **COMP** (Electric Blue), **NAM** (Crimson), **AMP** (Warm Gold), **CAB** (Violet), **RPK** (Cyan). |
| **Factory Chain Ordering** | Default factory chain places `AMP` before `NAM` (`GATE → COMP → AMP → NAM → CAB`). | Automatically enforces **`GATE → COMP → NAM → AMP → CAB`** so NAM drive/preamp captures sit cleanly in front of the amp block (matching real pedalboard signal flow). |
| **Top-Right Action Bar** | Text-heavy menu chips. | Three enlarged, rounded (`r=10`) **symbol buttons** — **Speaker** (Master Volume), **Swap** (Factory Chain ↔ RPK Effect Picker), and **Gear** (Settings & Global EQ) — with immediate visual focus and edit highlights. |
| **Encoder Responsiveness** | Global double-click detection (`RESONA_INPUT_DOUBLE`) introduces a ~250 ms click delay across views. | **Dynamic input policy**: `RESONA_INPUT_DOUBLE` is disabled on normal Home navigation so single clicks fire with **zero lag**, and enabled only where save-confirm double-clicks are needed. |
| **Knob 2 (Customize Encoder) Workflow** | Requires entering menus or configuring custom mappings to toggle drive/bypass or tweak parameters. | **Direct, context-aware control**:<br>• **Home Turn**: live-tweak the mapped parameter or mapped Global EQ band (or Master Volume fallback) with a full-screen readout popup.<br>• **Home Click**: instant **Bypass** toggle.<br>• **Home Long Press**: instant **NAM ON/OFF** toggle (turns any pre-loaded NAM overdrive/fuzz into a one-press stompbox).<br>• **Editor / Global EQ / Settings Turn**: directly adjusts the highlighted parameter, model, EQ band, or setting without click-to-edit. |
| **Global EQ Screen** | Basic list editing. | Visual **5-band graphic EQ** (`100 Hz`, `330 Hz`, `1 kHz`, `3.3 kHz`, `8 kHz`) + Master Level with live dB bars, Knob 2 direct adjustment, and persistent Knob 2 band mapping saved in the app store (`app_store_write`). |
| **Two-Way Remote Global EQ Bridge** | Not present in the factory app. | Built-in **7-bit-safe MIDI SysEx bridge** over **USB MIDI**, **Bluetooth LE MIDI**, and **UART MIDI** (`RESONA_MIDI_USB` / `BLE` / `UART`) plus compact `P->log()` serial telemetry for live two-way sync with **RESONA//DECK** and the `resona-lab` serial monitor. |
| **Two-Way BLE-MIDI Preset & Bypass Sync** | One-way platform MIDI handling only. | Respects `RESONA_SETTING_MIDI_CHANNEL` (OMNI or Ch 1–16): responds to **PC `0–49`** (preset recall), **CC `120`** (active preset query), and **CC `102`** (global enable/bypass), and automatically broadcasts **BLE-MIDI Program Change** whenever the active preset changes on the Box. |
| **RPK Custom Screens** | Supported by platform. | Seamlessly delegates rendering and encoder events to an RPK effect's custom screen when open, while preserving Bass Delight overlays and quick return to Home. |

---

## Controls Quick Reference

| Control | Home Screen | Effect Editor / Global EQ / Settings |
| --- | --- | --- |
| **Knob 1 Turn** | Move focus across Preset Card, Top Icons, and Chain Blocks (or browse presets / adjust volume / reorder block) | Scroll parameters, EQ bands, or settings (or adjust while in single-knob edit) |
| **Knob 1 Click** | Open focused item / confirm preset or save | Toggle ON/OFF or enter/exit single-knob edit |
| **Knob 1 Double Click** | Save As (when focused on Preset) or Quick Save | Quick Save current preset |
| **Knob 1 Long Press** | Reorder factory chain block (on block) / cancel preset browse | Return to Home |
| **Knob 2 Turn** | Live-tweak mapped parameter / mapped EQ band (falls back to Volume) | **Directly adjust** highlighted parameter, model, EQ band, or setting |
| **Knob 2 Click** | Toggle **Global Bypass** | Instant **Effect / Global EQ ON/OFF** toggle |
| **Knob 2 Long Press** | Instant **NAM ON/OFF** stomp toggle | **Map / unmap** highlighted parameter or EQ band to Knob 2 |

---

## Remote MIDI Protocols (RESONA//DECK & Wireless Controllers)

### 1. Two-Way Global EQ MIDI SysEx (`USB` / `BLE` / `UART`)
7-bit-safe SysEx protocol using non-commercial manufacturer ID `0x7D`, tag `'R' 'E'` (`0x52 0x45`), version `0x01`:
- **Signed half-dB encoding**: each `int8_t` value is offset by `+64` so bands (`-30..+30` half-dB = `-15.0..+15.0 dB`) map to `34..94` and level (`-24..+24` half-dB = `-12.0..+12.0 dB`) maps to `40..88`.

| Message | Direction | Length | Bytes |
| --- | --- | --- | --- |
| **`GEQ_GET`** | Host → Box | 7 B | `F0 7D 52 45 01 01 F7` |
| **`GEQ_STATE`** | Box → Host | 14 B | `F0 7D 52 45 01 02 <enabled> <b0+64> <b1+64> <b2+64> <b3+64> <b4+64> <level+64> F7` |
| **`GEQ_SET`** | Host → Box | 15 B | `F0 7D 52 45 01 03 <enabled> <b0+64> <b1+64> <b2+64> <b3+64> <b4+64> <level+64> <persist> F7` |

- `GEQ_SET` validates all fields with `resona_global_eq_valid()`, applies `P->global_eq_set()`, updates the on-screen UI mirror, logs a compact line via `P->log()` (e.g. `GEQ en=1 b=0,2,-4,3,1 lvl=0`), and replies with `GEQ_STATE` on the originating MIDI port.
- Any Global EQ change on the pedal (hardware UI or `RESONA_CHANGED_GLOBAL`) logs the state and broadcasts `GEQ_STATE` to both **USB MIDI** and **BLE MIDI**.

### 2. Two-Way BLE-MIDI Preset & Bypass Sync (SysEx v2 + Standard PC/CC)
Respects the Box's `MIDI CH` setting (`0` = OMNI / TX on Channel 1; `1..16` = exact channel), and also supports the reliable **Bass Delights BLE SysEx (`0x02`)** preset protocol:

| MIDI Message | Direction | Action |
| --- | --- | --- |
| **SysEx `F0 7D 52 45 02 01 F7`** | Host → Box | Queries current active preset → Box replies with SysEx `02 02 <slot>` + MIDI PC over `RESONA_MIDI_BLE` |
| **SysEx `F0 7D 52 45 02 02 <slot> F7`** | Box → Host | Automatically pushed (alongside standard PC) over `RESONA_MIDI_BLE` whenever the active preset changes |
| **SysEx `F0 7D 52 45 02 03 <slot> F7`** | Host → Box | Immediately switches to preset `0..49` and echoes active preset over `RESONA_MIDI_BLE` |
| **Program Change (`0xC0 | ch`, `0..49`)** | Host ↔ Box | Recalls preset `1..50` / broadcasts active preset over `RESONA_MIDI_BLE` |
| **CC `120`** (`0xB0 | ch`, `120`, `any`) | Host → Box | Queries current active preset → Box replies with SysEx `02 02 <slot>` + BLE-MIDI PC |
| **CC `102`** (`0xB0 | ch`, `102`, `0..127`) | Host → Box | Global audio enable (`val >= 64`) / bypass (`val < 64`) |

---

## Project Structure

- `resona.project.json` — Box App manifest (`Bass Delight`, `v1.1.0`, Platform API v1).
- `src/stage_app.c` — Main application state machine, encoder handling, preset/chain management, Global EQ SysEx bridge, and BLE-MIDI preset/bypass sync (`src/app.c` is kept in sync).
- `src/ui_theme.h` — High-contrast dark RGB565 color palette and per-engine accents.
- `src/ui_gfx.h` / `src/ui_gfx.c` — Fast integer-only 2D primitives, circular rounded rectangles (`r` up to 14), vertical peak meters, hero numerals, and crisp bitmap font rendering.
- `src/ui_views.h` / `src/ui_views.c` — Bootup splash screen, Home, Effect Editor, Effect Picker, Global EQ, Settings, System Info, and overlay renderers.

---

## Building & Installing

### Using Resona Creator Lab
1. Open this folder in **Resona Creator Lab**.
2. Click **Build** to compile the device `.rpk` (`build/org-example-my-box-app.rpk`) or preview in the Simulator.
3. Connect your Resona Box over USB and click **Install**.

### Using the `resona-lab` CLI
```bash
resona-lab build .
resona-lab app install build/org-example-my-box-app.rpk
```

---

## License

Licensed under the **GNU General Public License v3.0 (GPL-3.0)**.
