# Prospector ZMK Module

A [ZMK module](https://zmk.dev/docs/features/modules) that adds custom screens to the [Prospector](https://github.com/carrefinho/prospector) display dongle. It builds on [carrefinho's Prospector module](https://github.com/carrefinho/prospector-zmk-module).

<p align="center">
  <a href="docs/screens-and-themes.md"><img src="docs/images/prospector-tour.png" width="480" alt="Prospector screen showing modifiers, Caps Word, brightness, and diagnostics"></a>
  <br><em>The Operator layout with typing statistics, and the Diagnostics page</em>
</p>

- Four layouts for the main screen, all showing the active layer, held modifiers and the battery level of each half
- Six color themes for the Operator layout
- Optional Diagnostics and Keyboard Knight pages
- Brightness control from the keyboard, or automatic with a light sensor
- The screen turns off when you stop typing and comes back when you start again

[Screens & Themes](docs/screens-and-themes.md) has pictures of everything.

> [!IMPORTANT]
> This module only works with the Zephyr 4.1 version of ZMK (current `main`).

## Table of Contents

- [Installation](#installation)
- [Layouts](#layouts)
- [Operator Layout](#operator-layout)
- [Extra Pages](#extra-pages)
- [Keyboard Controls](#keyboard-controls)
- [Split Keyboards](#split-keyboards)
- [Turning the Screen Off When Idle](#turning-the-screen-off-when-idle)
- [Hardware Wiring](#hardware-wiring)
- [All Settings](#all-settings)
- [Troubleshooting](#troubleshooting)
- [Known Issues](#known-issues)

## Installation

Your ZMK keyboard should be set up with a dongle as central.

Add this module to your `config/west.yml` under `remotes` and `projects`:

```yaml
manifest:
  remotes:
    - name: zmkfirmware
      url-base: https://github.com/zmkfirmware
    - name: 280Zo                                 # <--- add this
      url-base: https://github.com/280Zo          # <--- and this
  projects:
    - name: zmk
      remote: zmkfirmware
      revision: main
      import: app/west.yml
    - name: prospector-zmk-module                 # <--- and these
      remote: 280Zo                               # <---
      revision: main                              # <---
  self:
    path: config
```

Then add the `prospector_adapter` shield to the dongle in your `build.yaml`:

```yaml
---
include:
  - board: xiao_ble//zmk
    shield: [YOUR KEYBOARD SHIELD]_dongle prospector_adapter
```

For more information on ZMK Modules and building locally, see [the ZMK docs page on modules.](https://zmk.dev/docs/features/modules)

The settings in the rest of this README go in your dongle's `.conf` file.

## Layouts

The layout is what the main screen looks like. There are four:

![The Classic, Radii, Field and Operator layouts](docs/images/status-screen-update-hero.png)

You get Classic unless you choose another one. Use one of these settings:

| Layout | Setting |
| --- | --- |
| Classic | None needed |
| Radii | `CONFIG_PROSPECTOR_STATUS_SCREEN_RADII=y` |
| Field | `CONFIG_PROSPECTOR_STATUS_SCREEN_FIELD=y` |
| Operator | `CONFIG_PROSPECTOR_STATUS_SCREEN_OPERATOR=y` |

Every layout shows a layer's `display-name`, or its number if it has none. To name a layer in your keymap:

```dts
keymap {
  compatible = "zmk,keymap";
  base {
    display-name = "Base";           # <--- add this
    bindings = <
      ...
    >;
  }
}
```

## Operator Layout

Everything in this section is only for the Operator layout.

### Typing statistics

<img src="docs/images/screens/home.png" width="400" alt="Operator layout with typing statistics">

The picture shows Operator with typing statistics turned on:

```ini
CONFIG_PROSPECTOR_STATUS_SCREEN_OPERATOR=y
CONFIG_PROSPECTOR_OPERATOR_SESSION_STATS=y
```

| On the screen | What it shows |
| --- | --- |
| `AVG WPM` | Your average typing speed |
| `KEYS` | How many keys you have pressed |
| `TOP WPM` | Your fastest 10 seconds |
| Thin bar under the numbers | Which hand is typing more. The marker drifts back to the center when you stop |
| Large meter | Your speed right now |
| Row under the layer line | Held modifiers, Caps Word and Caps Lock. Brightness shows here for a moment when you change it |

The numbers start over when the dongle restarts. A [key](#keyboard-controls) can reset the average and top speed.

<details>
<summary>How the average and top speeds are measured</summary>

- Each key press counts as one character at most, so a macro that types a whole word doesn't raise your speed.
- Shortcuts, arrows and other keys that don't type text are not counted. Backspace isn't a character, but the time it takes counts.
- A pause of more than 3 seconds ends a stretch of typing. Stretches shorter than 10 seconds are ignored, so both numbers stay at `0` until you have typed for 10 seconds.
- The large meter shows ZMK's own speed, which is measured differently.

</details>

### Themes

A theme changes the colors. You can choose the one the dongle starts with ([pictures](docs/screens-and-themes.md#themes)):

| Theme | Setting |
| --- | --- |
| Default | None needed |
| Ember | `CONFIG_PROSPECTOR_OPERATOR_THEME_EMBER=y` |
| Glacier | `CONFIG_PROSPECTOR_OPERATOR_THEME_GLACIER=y` |
| Synthwave | `CONFIG_PROSPECTOR_OPERATOR_THEME_SYNTHWAVE=y` |
| Sea Shells | `CONFIG_PROSPECTOR_OPERATOR_THEME_SEA_SHELLS=y` |
| GitHub | `CONFIG_PROSPECTOR_OPERATOR_THEME_GITHUB=y` |

You can also switch themes [from the keyboard](#keyboard-controls). To make your own, use the [theme editor](https://github.com/280Zo/charybdis-wireless-mini-zmk-firmware/blob/main/scripts/THEMES.md) in the Charybdis firmware repo.

You can also add a faint background pattern:

| Pattern | Setting |
| --- | --- |
| None | None needed |
| Dots | `CONFIG_PROSPECTOR_OPERATOR_TEXTURE_DOTS=y` |
| Fine grid | `CONFIG_PROSPECTOR_OPERATOR_TEXTURE_FINE_GRID=y` |
| Diagonal lines | `CONFIG_PROSPECTOR_OPERATOR_TEXTURE_HATCH=y` |

## Extra Pages

These pages work with every layout. Turn on the ones you want, then switch to them [from the keyboard](#keyboard-controls), or by swiping on the touch display:

- Swipe right from the main screen for Diagnostics, and left to go back.
- Swipe left from the main screen for Keyboard Knight, and right to go back.

### Diagnostics

Helps you check a new build or track down a connection problem.

```ini
CONFIG_PROSPECTOR_ENABLE_DIAGNOSTICS_PAGE=y
```

<img src="docs/images/diagnostics-page.png" width="400" alt="Prospector diagnostics page">

| On the screen | What it shows |
| --- | --- |
| `BALL` | How far the trackball has rolled. Set `CONFIG_PROSPECTOR_BALL_CPI` to your sensor's CPI for a better estimate |
| `TYPOS` | Backspace presses as a share of all key presses |
| `DROPS` | How often each half lost its connection |
| `BRIGHT` | Screen brightness. `A` is automatic, `M` is manual |
| `ALS` | Light sensor reading in lux, or `N/A` without a sensor |
| `UI MEM` | Memory used by the screen. The yellow mark is the highest use so far |
| `PERIPHERALS` | Signal strength (dB) and key processing time (ms) for each half. If the halves [report their side](#split-keyboards), a line below shows `V1` for a half on USB power and `V0` for one on battery |
| `FIRMWARE` | ZMK version |
| `UPTIME` | Time since the dongle started |

All counts start over when the dongle restarts.

<details>
<summary>What counts as a drop</summary>

A half also disconnects when it goes to sleep, which looks the same as a lost connection. A drop is only counted if that half had a key press in the last 9 minutes. If you have only used its trackball for longer than that, a real drop is not counted. The count stops at `9+`.

</details>

### Keyboard Knight

An animated knight who reacts to your typing. He sleeps when you stop, stands guard while you type, and charges at 60 WPM and above.

```ini
CONFIG_PROSPECTOR_ENABLE_AVATAR_PAGE=y
```

<img src="docs/images/screens/keyboard-knight.png" width="800" alt="Keyboard Knight charge animation frames">

### Hidden Extra

This needs Keyboard Knight too.

```ini
CONFIG_PROSPECTOR_ENABLE_AVATAR_PAGE=y
CONFIG_PROSPECTOR_ENABLE_HIDDEN_EXTRA=y
```

## Keyboard Controls

Add the includes you need to the top of your keymap:

```dts
#include <dt-bindings/prospector/display_page.h>
#include <dt-bindings/prospector/brightness.h>
#include <dt-bindings/prospector/theme.h>
```

Then put any of these on a key:

| Binding | What it does |
| --- | --- |
| **Pages** | |
| `&pdp PDP_NEXT` | Next page |
| `&pdp PDP_PREV` | Previous page |
| `&pdp PDP_STATUS` | Main screen |
| `&pdp PDP_DIAGNOSTICS` | Diagnostics |
| `&pdp PDP_AVATAR` | Keyboard Knight |
| **Brightness** | |
| `&pbl PBL_INC` | Brighter, and switch to manual |
| `&pbl PBL_DEC` | Dimmer, and switch to manual |
| `&pbl PBL_TOG` | Switch between automatic and manual |
| `&pbl PBL_AUTO` | Automatic |
| `&pbl PBL_MANUAL` | Manual, at the current brightness |
| `&pbl PBL_SET 75` | Manual, at 75% |
| **Operator layout** | |
| `&pth PTH_NEXT` | Next theme |
| `&pth PTH_PREV` | Previous theme |
| `&ptr` | Reset the average and top speed. Needs no include |

## Split Keyboards

The battery levels appear in the order the halves were paired. After flashing the dongle, pair the left half first, then the right. With more than two, pair them from left to right.

With the Operator layout, the halves can report their side instead, and then the order doesn't matter. This also shows a plug icon when a half is connected to USB. Add this to the dongle and both halves:

```ini
CONFIG_PROSPECTOR_POWER_STATUS=y
```

Then tell each half which side it is, `1` for left or `2` for right:

```ini
# Left half
CONFIG_PROSPECTOR_SPLIT_SIDE=1
```

## Turning the Screen Off When Idle

The backlight turns off when ZMK goes idle or to sleep, and comes back when you type. To blank the display as well, and to choose how long to wait:

```ini
CONFIG_ZMK_DISPLAY_BLANK_ON_IDLE=y
# 5 minutes, in milliseconds
CONFIG_ZMK_IDLE_TIMEOUT=300000
```

## Hardware Wiring

Use these tables to connect the electronics. You can solder everything together, or use connectors so parts are easy to remove.

### Display

The same for the non-touch (SKU 24382) and touch (SKU 27057) displays.

| Signal Name | nice!nano Pin | nice!nano GPIO | XIAO Pin | XIAO GPIO | Function | Prospector Wiring Note |
| --- | --- | --- | --- | --- | --- | --- |
| VCC | VCC | - | 3V3 | - | 3.3V Power | Direct to controller 3.3V |
| GND | GND | - | GND | - | Ground | Direct to controller GND |
| LCD_DIN | D4 | P0.22 | D10 | P1.15 | SPI MOSI | Data from controller to display |
| LCD_CLK | D3 | P0.20 | D8 | P1.13 | SPI SCK | Serial clock |
| LCD_CS | D7 | P0.11 | D9 | P1.14 | SPI chip select | Active low |
| LCD_DC | D5 | P0.24 | D7 | P1.12 | Data/command | High=data, low=command |
| LCD_RST | D6 | P1.00 | D3 | P0.29 | Display reset | Active low reset |
| LCD_BL | D1 | P0.06 | D6 | P1.11 | Backlight PWM | PWM brightness control |

### Touch

Only for the touch display (SKU 27057).

| Signal Name | nice!nano Pin | nice!nano GPIO | XIAO Pin | XIAO GPIO | Function | Prospector Wiring Note |
| --- | --- | --- | --- | --- | --- | --- |
| TP_SDA | D20 | P0.29 | D4 | P0.04 | I2C SDA | Shared I2C data line |
| TP_SCL | D21 | P0.31 | D5 | P0.05 | I2C SCL | Shared I2C clock line |
| TP_RST | D0 | P0.08 | D1 | P0.03 | Touch reset | Active low reset |
| TP_IRQ | D8 | P1.04 | D0 | P0.02 | Touch interrupt | Active low interrupt |

### Light sensor

The APDS9960 is optional. Automatic brightness needs it.

| APDS9960 Pin | nice!nano Pin | nice!nano GPIO | XIAO Pin | XIAO GPIO | Function | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| INT | D2 | P0.17 | D2 | P0.28 | Interrupt | Active low with pull-up |
| SCL | D21 | P0.31 | D5 | P0.05 | I2C SCL | Shared with touch SCL if touch is used |
| SDA | D20 | P0.29 | D4 | P0.04 | I2C SDA | Shared with touch SDA if touch is used |
| VCC / VIN | VCC / 3V3 | - | 3V3 | - | Power | Use 3.3V |
| GND | GND | - | GND | - | Ground | Common ground |
| VL / LED / 3Vo | - | - | - | - | Breakout-dependent | Unused by this firmware |

## All Settings

### Brightness
| Name | Description | Default |
| ---- | ----------- | ------- |
| `CONFIG_PROSPECTOR_USE_AMBIENT_LIGHT_SENSOR` | Set the brightness from the light sensor. Use `n` if you don't have one | y |
| `CONFIG_PROSPECTOR_FIXED_BRIGHTNESS` | Brightness without a light sensor, from 1 to 100 | 50 |
| `CONFIG_PROSPECTOR_BRIGHTNESS_STEP` | How much each brightness key press changes, in percent | 10 |

The module has its own driver for the APDS9960 light sensor. Leave Zephyr's driver off (`CONFIG_APDS9960=n`), because only one of them can use the sensor.

### Display
| Name | Description | Default |
| ---- | ----------- | ------- |
| `CONFIG_PROSPECTOR_ROTATE_DISPLAY_180` | Turn the picture upside down | n |
| `CONFIG_PROSPECTOR_LAYER_NAME_UPPERCASE` | Show layer names in capitals (Operator and Radii only) | y |

### Modifiers
| Name | Description | Default |
| ---- | ----------- | ------- |
| `CONFIG_PROSPECTOR_SHOW_MODIFIERS` | Show held modifiers | y |
| `CONFIG_PROSPECTOR_SHOW_INACTIVE_MODIFIERS` | Show the other modifiers dimmed (Classic and Field only) | y |
| `CONFIG_PROSPECTOR_MODIFIER_ORDER` | Order of the modifiers: G=GUI, A=Alt, C=Ctrl, S=Shift | "GACS" |

Modifiers use Mac names by default. For others, set `CONFIG_PROSPECTOR_MODIFIER_OS_WINDOWS=y` or `CONFIG_PROSPECTOR_MODIFIER_OS_GENERIC=y`.

### Field layout
| Name | Description | Default |
| ---- | ----------- | ------- |
| `CONFIG_PROSPECTOR_ANIMATION_WPM_REFERENCE` | WPM value at which animation reaches max speed | 70 |
| `CONFIG_PROSPECTOR_ANIMATION_INTENSITY_DECAY_SEC` | Seconds for lines to fade out after typing stops | 30 |
| `CONFIG_PROSPECTOR_ANIMATION_FLOW_DECAY_SEC` | Seconds for line directions and length to settle | 300 |

## Troubleshooting

### RAM overflow error

If you encounter a `region 'RAM' overflowed` error when building, add the following to your `.conf` file to reduce the display buffer size:

```ini
CONFIG_LV_Z_VDB_SIZE=25
```

## Known Issues

- One peripheral may fail to register key presses after connecting to the dongle; reset the affected peripheral to fix. https://github.com/zmkfirmware/zmk/issues/3156
- Operator, Radii: battery display only supports up to three peripherals

## Making Screen Images

To draw the Operator screen as an image for documentation, see [Operator Status Render](docs/operator-status-render.md).
