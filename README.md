# Stage Box UI

A clean, high-contrast Box App built from scratch for the Resona Box's **1.7-inch (320×172)** screen. Designed for standing-height legibility on a pedalboard and fast two-knob editing without menu diving.

## How to use it

1. Open this project in **Resona Creator Lab**, click **Build** to preview it in the Simulator, and **Install** to load it on your Resona Box.
2. The **Home** screen shows a large hero preset number (`01`–`50`), preset name, active amp/cab summary, live IN/OUT peak-hold meters, quick chips (`VOL`, `FX SWAP`, `SETTINGS`), and all 5 color-coded chain blocks (`GATE`, `COMP`, `AMP`, `NAM`, `CAB`) at once.
3. Turn **Knob 1** to move focus and click to open an effect, browse presets, swap between the Factory Chain and installed `.rpk` effects, or open Settings / Global EQ / System Info.
4. Inside the **Effect Editor**, **Global EQ**, or **Settings**, turn **Knob 2** to adjust the highlighted parameter directly — no click-to-edit needed.

## Controls

| Control | Home | Editor / Global EQ / Settings |
| --- | --- | --- |
| **Knob 1 Turn** | Move focus (or browse presets / adjust volume / reorder block) | Scroll parameters, bands, or settings (or adjust while editing) |
| **Knob 1 Click** | Open focused item / confirm preset or save | Toggle ON/OFF or enter/exit single-knob edit |
| **Knob 1 Double Click** | Save As (on Preset) or Quick Save current preset | Quick Save current preset |
| **Knob 1 Long Press** | Reorder factory chain block (on block) / cancel browse | Return to Home |
| **Knob 2 Turn** | Live tweak mapped parameter (full-screen readout) | **Directly adjust** highlighted parameter, model, EQ band, or setting |
| **Knob 2 Click** | Custom action (`ENC2 PRESS`, default: Preset +) | Instant Effect / Global EQ **ON/OFF** toggle |
| **Knob 2 Long Press** | Custom action (`ENC2 LONG`, default: Bypass) | **Map / unmap** highlighted parameter or EQ band to Knob 2 |

## Changes

- 1.0.0: Complete from-scratch 1.7-inch stage interface with hero preset numerals, color-coded signal chain pills, direct Knob 2 editing, visual 5-band graphic EQ, brightness & block-size settings, RGB LED feedback, and live system telemetry.
