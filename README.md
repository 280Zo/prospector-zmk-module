# Prospector ZMK Module

This is a [ZMK module](https://zmk.dev/docs/features/modules) that adds custom status screens to the [Prospector](https://github.com/carrefinho/prospector) display dongle.

<p align="center">
  <a href="docs/screens-and-themes.md"><img src="docs/images/prospector-tour.png" width="480" alt="Prospector screen showing modifiers, Caps Word, brightness, and diagnostics"></a>
</p>

> [!IMPORTANT]
> This branch is a work-in-progress and is only compatible with the Zephyr 4.1 version of ZMK (current main).

## Table of Contents

- [Features](#features)
- [Installation](#installation)
- [Status Screens](#status-screens)
- [Usage](#usage)
- [Display Page Controls](#display-page-controls)
- [Diagnostics Screen](#diagnostics-screen)
- [Keyboard Knight](#keyboard-knight)
- [Hidden Extra](#hidden-extra)
- [Hardware Wiring](#hardware-wiring)
- [Brightness Controls](#brightness-controls)
- [Idle Timeout (Display + Backlight)](#idle-timeout-display--backlight)
- [Configuration](#configuration)
- [Troubleshooting](#troubleshooting)
- [Known Issues](#known-issues)

## Features

- Four status screen layouts to choose from
- Display blanks and backlight turns off on idle/sleep, then restores on activity
- Active layer display
- Peripheral battery status
- BLE profile and output indicator
- Active modifier display
- Caps word indicator
- Optional diagnostics and Keyboard Knight display pages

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

## Status Screens

See [Screens & Themes](docs/screens-and-themes.md) for pictures of the home screen, color themes, diagnostics, and Keyboard Knight.

![Four status screen layouts for Prospector](docs/images/status-screen-update-hero.png)

Classic is used by default. To choose a different screen, add one of the following to your `.conf` file:

```ini
CONFIG_PROSPECTOR_STATUS_SCREEN_RADII=y
CONFIG_PROSPECTOR_STATUS_SCREEN_FIELD=y
CONFIG_PROSPECTOR_STATUS_SCREEN_OPERATOR=y
```

To make Operator screen images for documentation, see
[Operator Status Render](docs/operator-status-render.md). The render script
compiles the Operator LVGL widgets locally and keeps ZMK, Zephyr and LVGL in a
Git-ignored cache.

### Operator session statistics

Enable `CONFIG_PROSPECTOR_OPERATOR_SESSION_STATS=y` with the Operator layout and
modifier frontend. The top row shows your average WPM on the left, a compact
keycode-press count in the middle (`12.3K` at 12,345; the font has no lowercase, so
`K` matches `M`; Diagnostics keeps `12.3k`) and your top WPM on the right. The thin bar
below them shows key balance: its marker leans toward the half you have just been
typing on and drifts back to center once a second. Presses that complete a combo
count; a combo's internal re-sends of a press count once.

Average and top WPM measure real typing:

- Each key you press counts as one character at most, so a combo or macro that types a
  whole word adds only the keys you pressed.
- Shortcuts, arrows and other non-text keys don't count. Backspace isn't a character, but
  the time it takes counts.
- A pause of more than 3 seconds ends a stretch of typing. Stretches shorter than 10
  seconds are ignored, so both numbers show `0` until you've typed for 10 seconds.
- The average covers all counted typing time since the last restart or reset. It keeps
  running totals, so it uses the same small amount of memory after months.
- Top WPM is your best 10 seconds in a row.

The live WPM meter and its gray recent-peak marker sit below the top row and still show ZMK's
raw speed.

The modifier row sits below the layer line. Inactive configured modifiers are
dim; active modifiers are cyan. Its single fixed-width Caps slot shows CAPS WORD,
replaced by CAPS LOCK whenever the selected connected host reports Caps Lock;
switching between them never moves the other words. Brightness
temporarily replaces this row for 1500 ms with a percentage or `Auto`, then
restores the latest modifier state. On the Keyboard Knight page, brightness and
modifiers show in a small pop-up instead. The Diagnostics page shows only modifiers that
way, because it already lists the brightness.

Statistics reset when the dongle restarts, not when a half disconnects, the page
changes or the display sleeps. To start the average and top WPM over from the keyboard, put
a `zmk,behavior-prospector-top-reset` behavior on a key; the other counters stay.
The balance follows reported LEFT/RIGHT identity, including late discovery; before
any presses its marker sits at the center tick. The key count and balance live only
on this screen; Diagnostics shows BALL, TYPOS and DROPS from the same telemetry.

## Usage

For split keyboards, the peripheral battery widget arranges sub-widgets in pairing order. After flashing the dongle, pair the left side first, then the right side. For more than two peripherals, pair them left to right.

With the Operator layout and `CONFIG_PROSPECTOR_POWER_STATUS` enabled on the dongle and both halves, pairing order no longer matters: set `CONFIG_PROSPECTOR_SPLIT_SIDE=1` on the left half and `CONFIG_PROSPECTOR_SPLIT_SIDE=2` on the right half, and each half reports its side so the battery circles and Diagnostics rows are placed by side. (Classic, Radii and Field layouts still follow pairing order.)

The layer display shows the `display-name` property when available, falling back to the layer index otherwise. To add a `display-name` to a keymap layer:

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

## Display Page Controls

Prospector exposes a `&pdp` behavior for switching display pages. Add this include to the top of
your keymap:

```dts
#include <dt-bindings/prospector/display_page.h>
```

Then bind keys like this:

```dts
bindings = <
  &pdp PDP_NEXT         /* switch to the next display page */
  &pdp PDP_PREV         /* switch to the previous display page */
  &pdp PDP_STATUS       /* switch directly to the theme status page */
  &pdp PDP_DIAGNOSTICS  /* switch directly to the diagnostics page */
  &pdp PDP_AVATAR       /* switch directly to Keyboard Knight */
>;
```

The CST816S touch screen can also switch pages with swipe gestures. Swipe right from the status
screen to show diagnostics. Swipe left from diagnostics to return to the status screen. Swipe left
from the status screen to show Keyboard Knight, and swipe right from Keyboard Knight to return to
the status screen.

## Diagnostics Screen

The diagnostics screen is a compact runtime dashboard for the Prospector dongle. It is shown as a
display overlay, so the normal ZMK status screen remains the primary display page.

Enable the diagnostics page in your firmware `.conf` with:

```ini
CONFIG_PROSPECTOR_ENABLE_DIAGNOSTICS_PAGE=y
```

<img src="docs/images/diagnostics-page.png" width="480" alt="Prospector diagnostics page">

| Section | Description |
| --- | --- |
| `BALL` | Distance the split trackball has rolled since the dongle started, including while scrolling: `12.4m`, then `12.3km` from 1 km and `123km` from 100 km. Computed from the peripheral's raw sensor motion (ahead of your input processors, so slow and scroll layers still count real travel) at `CONFIG_PROSPECTOR_BALL_CPI` (default 800), so it is approximate. Mouse-key movement is not counted. |
| `TYPOS` | Backspace presses as a share of all key presses (the same total as the Operator `KEYS` count), to one decimal, for example `6.2%`; `--` before the first press. A held Backspace counts once. |
| `DROPS` | Connection drops per half since startup, by side (`L0 R2`), capped at `9+`. A drop counts only if that half had a key press in the last 9 minutes, because each half's own 10-minute idle sleep disconnects exactly like a dropout. A half used only for trackball movement for over 9 minutes would therefore not count a real drop. Peripheral rows are labeled `L`/`R` when the halves report their side, otherwise `P1`/`P2` in pairing order. All three reset on reboot. |
| `BRIGHT` | Current Prospector backlight brightness. `A 80%` means ambient-light auto mode; `M 80%` means manual or fixed mode. |
| `ALS` | Last cached ambient light reading from the APDS9960 brightness sampler, shown in lux. Non-ALS builds, or builds with no valid sample yet, show `N/A`. |
| `UI MEM` | Display (LVGL) memory in use (to 0.1 KiB) out of the configured pool, for example `20.3/32k`, updated every second. Usage drops when screen items are freed, but most items are created once and kept, so it usually stays fairly flat. The bar shows the same ratio; the yellow tick marks the highest use since boot. This pool is the only memory on the dongle that grows and shrinks at runtime; everything else is reserved at build time. |
| `PERIPHERALS` | Split peripheral rows. Each row shows RSSI in dB and measured central-side key processing latency in milliseconds. The latency value starts when the central receives a split position event, so it does not include switch debounce or BLE airtime before receipt. |
| `FIRMWARE` | ZMK application version from Zephyr's generated `APP_VERSION_STRING`, shown as `zmk <version>`. |
| `UPTIME` | Time since boot, capped to a fixed-width `999d 23h 59m` format. |

## Keyboard Knight

Keyboard Knight is an optional animated avatar page for Prospector display builds.

![Keyboard Knight charge animation source sheet](docs/images/avatar-knight-charge-sheet.png)

The knight uses a compact indexed pixel-art renderer rather than a raw LVGL image descriptor. It
sleeps at `0 wpm`, idles in guard stance while typing normally, and charges at `60 wpm` and above.
The page avoids animation work while hidden.

Enable Keyboard Knight in your firmware `.conf` with:

```ini
CONFIG_PROSPECTOR_ENABLE_AVATAR_PAGE=y
```

## Hidden Extra

Enable the optional hidden extra in your firmware `.conf` with:

```ini
CONFIG_PROSPECTOR_ENABLE_HIDDEN_EXTRA=y
```

## Hardware Wiring

Follow the pin-out diagram and tables to connect the electronics. You can solder
everything together, or use mechanical connections so parts are easy to remove and
modify.

Display - Both SKU: 24382 and SKU: 27057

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

Display Touch

| Signal Name | nice!nano Pin | nice!nano GPIO | XIAO Pin | XIAO GPIO | Function | Prospector Wiring Note |
| --- | --- | --- | --- | --- | --- | --- |
| TP_SDA | D20 | P0.29 | D4 | P0.04 | I2C SDA | Shared I2C data line |
| TP_SCL | D21 | P0.31 | D5 | P0.05 | I2C SCL | Shared I2C clock line |
| TP_RST | D0 | P0.08 | D1 | P0.03 | Touch reset | Active low reset |
| TP_IRQ | D8 | P1.04 | D0 | P0.02 | Touch interrupt | Active low interrupt |

APDS9960 Ambient Light Sensor (optional, needed for auto-brightness):

| APDS9960 Pin | nice!nano Pin | nice!nano GPIO | XIAO Pin | XIAO GPIO | Function | Notes |
| --- | --- | --- | --- | --- | --- | --- |
| INT | D2 | P0.17 | D2 | P0.28 | Interrupt | Active low with pull-up |
| SCL | D21 | P0.31 | D5 | P0.05 | I2C SCL | Shared with touch SCL if touch is used |
| SDA | D20 | P0.29 | D4 | P0.04 | I2C SDA | Shared with touch SDA if touch is used |
| VCC / VIN | VCC / 3V3 | - | 3V3 | - | Power | Use 3.3V |
| GND | GND | - | GND | - | Ground | Common ground |
| VL / LED / 3Vo | - | - | - | - | Breakout-dependent | Unused by this firmware |

## Brightness Controls

Prospector exposes a `&pbl` behavior for display backlight control. Add this include to the top of
your keymap:

```dts
#include <dt-bindings/prospector/brightness.h>
```

Then bind keys like this:

```dts
bindings = <
  &pbl PBL_TOG  /* toggle ambient sensor/manual mode */
  &pbl PBL_INC  /* switch to manual mode and brighten */
  &pbl PBL_DEC  /* switch to manual mode and dim */
>;
```

Additional commands are available:

```dts
&pbl PBL_AUTO      /* force ambient sensor mode */
&pbl PBL_MANUAL    /* force manual mode at the current brightness */
&pbl PBL_SET 75    /* switch to manual mode and set 75% brightness */
```

`PBL_INC` and `PBL_DEC` use `CONFIG_PROSPECTOR_BRIGHTNESS_STEP`, which defaults to `10`.

## Idle Timeout (Display + Backlight)

`CONFIG_ZMK_IDLE_TIMEOUT` controls when ZMK transitions from `ACTIVE` to `IDLE` after no input activity.

To blank the display at idle, also enable:

```ini
CONFIG_ZMK_DISPLAY_BLANK_ON_IDLE=y
```

When that timeout is reached:
- ZMK display blanking turns the screen off.
- Prospector backlight is set to `0`.

`CONFIG_ZMK_DISPLAY_BLANK_ON_IDLE` affects display blanking only. Backlight shutoff is handled by this module on `IDLE`/`SLEEP` activity events.

When activity returns:
- The display is unblanked by ZMK.
- Backlight is restored by this module:
  - fixed mode: `CONFIG_PROSPECTOR_FIXED_BRIGHTNESS`
  - ambient mode: current sensor-driven brightness

Set the timeout in your dongle `.conf` file (value is in milliseconds):

```ini
# 5 minutes of inactivity before IDLE
CONFIG_ZMK_IDLE_TIMEOUT=300000
CONFIG_ZMK_DISPLAY_BLANK_ON_IDLE=y
```

Optional: if you also use ZMK sleep behavior, this module handles both `IDLE` and `SLEEP` by keeping the backlight off until activity resumes.

## Configuration

To customize, add config options to your `.conf` file:
```ini
CONFIG_PROSPECTOR_USE_AMBIENT_LIGHT_SENSOR=n
CONFIG_PROSPECTOR_FIXED_BRIGHTNESS=80
```

### General
| Name | Description | Default |
| ---- | ----------- | ------- |
| `CONFIG_PROSPECTOR_ROTATE_DISPLAY_180` | Rotate the display 180 degrees | n |
| `CONFIG_PROSPECTOR_USE_AMBIENT_LIGHT_SENSOR` | Use ambient light sensor for auto brightness | y |
| `CONFIG_PROSPECTOR_FIXED_BRIGHTNESS` | Fixed display brightness when not using ambient light sensor | 50 (1-100) |
| `CONFIG_PROSPECTOR_BRIGHTNESS_STEP` | Brightness percentage-point step for `&pbl PBL_INC` / `&pbl PBL_DEC` | 10 |
| `CONFIG_PROSPECTOR_LAYER_NAME_UPPERCASE` | Convert layer names to uppercase (Operator and Radii only) | y |
| `CONFIG_ZMK_IDLE_TIMEOUT` | Inactivity time before ZMK enters `IDLE` (backlight turns off; display blanking also requires `CONFIG_ZMK_DISPLAY_BLANK_ON_IDLE`) | 300000 |

> [!NOTE]
> Prospector display backlight is forced to `0` when ZMK enters `IDLE` or `SLEEP`, and restored when activity returns to `ACTIVE`.
> In fixed mode it restores to `CONFIG_PROSPECTOR_FIXED_BRIGHTNESS`; in ambient-light mode it restores to the current sensor-driven brightness.

When ambient-light brightness is enabled, Prospector uses a module-owned APDS9960 patch driver
(`CONFIG_PROSPECTOR_APDS9960`). It keeps the normal Zephyr sensor API in use while narrowing the
driver to the display backlight's ALS-only needs. This patch avoids the stock driver's proximity
setup and handles an interrupt edge case where the APDS9960 INT line can already be active before
the fetch path starts waiting.

Do not also enable Zephyr's APDS9960 driver; leave `CONFIG_APDS9960=n` so only one driver binds to
the `avago,apds9960` devicetree node.

### Modifiers
| Name | Description | Default |
| ---- | ----------- | ------- |
| `CONFIG_PROSPECTOR_SHOW_MODIFIERS` | Display modifier key indicators | y |
| `CONFIG_PROSPECTOR_SHOW_INACTIVE_MODIFIERS` | Show inactive modifiers dimmed (Classic and Field only) | y |
| `CONFIG_PROSPECTOR_MODIFIER_ORDER` | Order of modifiers: G=GUI, A=Alt, C=Ctrl, S=Shift | "GACS" |

### Field-specific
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
