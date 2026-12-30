# Operator Status Render

Use `tools/render_operator_status.py` to generate Operator status screen images
for docs and visual checks.

The script compiles the real Operator LVGL widget C files and converted LVGL
fonts, feeds them the ZMK state you choose through host stubs, and saves the
LVGL framebuffer as a PNG.

## Dependency Cache

The script looks for LVGL in this order:

```text
--lvgl-dir
LVGL_DIR
.render-cache/operator/zmk-workspace/modules/lib/gui/lvgl
nearby local ZMK workspaces
```

If no usable LVGL checkout is found, the script automatically prepares the
ignored cache at `.render-cache/operator/`: it creates a local virtualenv,
installs `west`, initializes a ZMK workspace, and runs `west update`. ZMK,
Zephyr, and LVGL are not committed because `.render-cache/` is ignored.

To prepare the cache ahead of time:

```sh
python tools/render_operator_status.py --prepare-deps
```

## Interactive Render

```sh
python tools/render_operator_status.py --interactive
```

It prompts for every visible Operator state value:

```text
WPM
active modifiers
caps word state
modifier order
layer display name
layer count / horizontal bars
active layer index
peripheral battery levels
peripheral connection states
USB/BLE output
BLE profile count
selected BLE profile
PNG scale
output path
```

`PNG scale` is an integer output multiplier. The firmware screen is 280x240
pixels. `--scale 3` writes an 840x720 PNG with nearest-neighbor enlargement,
which is easier to read in documentation and keeps the screen geometry the same.

You can also pass the same state as options:

```sh
python tools/render_operator_status.py \
  --wpm 67 \
  --mods shift \
  --layer Base \
  --layer-count 5 \
  --active-layer 0 \
  --batteries 65,11 \
  --connected yes,yes \
  --transport usb \
  --profile-count 4 \
  --profile 1 \
  --output docs/images/operator.png
```

Those values are the defaults, so this shorter command makes the same image:

```sh
python tools/render_operator_status.py
```

Useful options:

```text
--lvgl-dir path/to/lvgl
--wpm 67
--mods gui,shift
--caps-word
--batteries 65,11
--connected yes,no
--transport usb|ble
--profile-count 4
--profile 1
--layer Base
--layer-count 5
--active-layer 0
--scale 3
--output path/to/render.png
```
