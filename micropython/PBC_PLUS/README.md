# PicoBoy Color Plus -- MicroPython board variant

This is the `PBC_PLUS` board variant for the MicroPython rp2 port,
targeting the RP2350A with 16 MB external flash.

It provides a REPL over USB-CDC, the standard `machine` module, and two
C modules on top: `pbc_display` (ST7789 240x280, drawing primitives, three
font sizes, PNG loading) and `pbc_hw` (buttons with callbacks, accelerometer,
battery voltage, RGB LED, tone output). The Python layer `pbc.py` wraps both
and adds `Canvas`, `Sprite`, `load_image()`, a program menu and `help()`.

## Files in this directory

| File | Purpose |
| --- | --- |
| `mpconfigboard.h` | MicroPython board config (name, default SPI/I2C pins) |
| `mpconfigboard.cmake` | CMake glue: platform = `rp2350-arm-s`, custom board header dir, manifest |
| `pbc_plus.h` | pico-sdk board header: 16 MB flash, crystal config |
| `manifest.py` | Frozen-module manifest: port defaults, `pbc`, `turtle`, `png` and the board's own `_boot.py` (error screen for a damaged filesystem) |
| `board.json` | Metadata for the MicroPython build system |
| `pins.csv` | Pin assignment reference (informational) |
| `README.md` | This file |

## Building (Linux)

> If you are working inside the PBC+ repository, `../build.sh` does all of
> this for you — it fetches MicroPython v1.29.0, mirrors this directory into
> the rp2 boards folder and builds. The steps below are the manual equivalent,
> useful when dropping this board into an existing MicroPython checkout.


Tested with Ubuntu 24.04. Requires `arm-none-eabi-gcc` >= 13,
`cmake` >= 3.20, `python3`, and `build-essential`.

```bash
sudo apt install gcc-arm-none-eabi cmake build-essential python3
```

Then:

```bash
git clone https://github.com/micropython/micropython.git
cd micropython
git checkout v1.29.0     # commit 0fd6c573ea815774668bbb16b8e197c8822368b2
git submodule update --init lib/pico-sdk lib/tinyusb
( cd lib/pico-sdk && git submodule update --init )

# Drop this whole directory into the rp2 boards folder:
cp -r /path/to/PBC_PLUS ports/rp2/boards/

# Cross-compiler for frozen .py modules:
make -C mpy-cross

# Build the firmware:
cd ports/rp2
make BOARD=PBC_PLUS submodules
make BOARD=PBC_PLUS
```

The pico-sdk bundled with v1.29.0 requires picotool 2.3.0. If an older
picotool is installed system-wide, configuration fails with
"Incompatible picotool installation found". Let the SDK build its own
copy instead (the environment variable of the same name is not honoured,
it must be a CMake variable; the rp2 Makefile appends to `CMAKE_ARGS`
from the environment):

```bash
export CMAKE_ARGS="-DPICOTOOL_FORCE_FETCH_FROM_GIT=1"
```

The resulting UF2 lives at:

```
ports/rp2/build-PBC_PLUS/firmware.uf2
```

## Flashing

Hold BOOTSEL on the PBC+ while plugging in USB. An `RP2350` mass-
storage volume mounts on the host; drag-drop `firmware.uf2` onto it.
The device reboots automatically.

## Smoke test

After flashing, the PBC+ enumerates as a USB-CDC serial device. Open
it with Thonny, `mpremote`, or any terminal program (baud rate is
irrelevant for CDC). You should land in the MicroPython REPL.

Quick sanity check from the REPL:

```python
import sys
print(sys.implementation)
# (name='micropython', version=(1, 29, 0, ''), ...)

from machine import Pin
red = Pin(14, Pin.OUT)   # status LED, red
red.on()                  # should light up
red.off()
```

If the LED toggles, step 1 is good and we can move on to the display
C module.

## Collision checks

Three checks are available; all return `True`/`False`:

```python
hero.touches(enemy)        # two sprites: bounding boxes overlap
hero.on_color(pbc.RED)     # an opaque sprite pixel sits over RED on
                           # Sprite._background (False without one)
t.on_color(pbc.RED)        # turtle: the pixel 3 px ahead is RED
t.on_color(pbc.RED, 6)     # ... or 6 px ahead
```

`Sprite.on_color` ignores the sprite's transparent (colour-key) pixels.
`Turtle.on_color` looks ahead so the turtle's own trail does not count;
where the marker covers the probed pixel it reads the area saved under
the marker. On a slanted heading the two pixels next to the probe on the
turtle's side count too, so a 1-px diagonal line can't be crossed through
the gap between its pixels. Walls should still be thicker than the
look-ahead distance. A demo lives in `../beispiele/kollision.py`.

## Link cable: two PicoBoys

`import link` connects two devices over a USB-C cable (D+, D- and GND
connected, **VBUS not**, the same cable as for PBCemu's link play):

```python
import link
link.start()                 # the USB port now carries the link
while not link.connected():  # the other PicoBoy answers
    pass
link.send((x, y))            # number, text, True/False/None or a list of those
pos = link.get()             # the partner's latest value, None if none yet
if link.first(): ...         # True on exactly one of the two devices
link.stop()                  # USB back on
```

Each side holds one value; a 1 ms timer swaps the two in the background
about 30 times a second (no fixed roles: whoever knocks first sets the
pace). `send()` replaces the value, `get()` returns the latest one, so a
value that is replaced before the next swap is never seen by the partner:
send states (positions, scores), not single events. A value takes up to
56 bytes as JSON text; a tuple arrives as a list. `connected()` turns
False one second after the last swap.

While the link runs there is no USB (no REPL, no `print` to the PC):
save link programs on the device and start them from the menu. The menu
stops the link when the program ends, as does every soft reset. A program
started by hand that ends with the link still running leaves USB off
until `link.stop()` or the reset button.

Unused, the module costs about 3.5 KB of RAM (line code that has to run
from RAM, and buffers); no timer runs before `link.start()`. The line
itself is `modules/pbc_link/usblink.c`, the same code as in PBCemu. Two
PBConPC windows started with `--link` test it without devices. A game for
two is in `../beispiele/link_pong.py`.

## Roadmap

1. [x] Board variant + minimal build (this).
2. [ ] C user module `display`: ST7789 driver, PIO-DMA byte-swap,
       `framebuf`-compatible API for both direct and buffered drawing,
       12 px sans-serif font, PNG decoder, backlight PWM.
3. [ ] C user module `pbc_hw`: SK6805 PIO driver, STK8BA58 over I2C,
       battery ADC, tone PWM, status LEDs, button state tracking.
4. [ ] Frozen Python modules: rewritten `pbc.py` (English API,
       `pressed_a()` / `was_pressed_a()` / `on_press_a()`, separate
       per-axis accelerometer accessors) and `turtle.py` (bug-fixed).
5. [ ] Filesystem image with default `main.py` that calls the menu.

## License

MIT, matching MicroPython itself.
