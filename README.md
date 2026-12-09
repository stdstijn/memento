# Memento

<p align="center">
  <img src="docs/images/frame-render.jpg" width="600" alt="Render of the Memento frame: a wooden bezel around the e-paper photo, with a blue light line below it">
</p>

A battery-powered e-paper photo frame for the Inkplate 6COLOR. It shows one photo at a time from a
shuffled collection, changes it every few hours or on a button press, and sleeps in between. Photos
are added from a phone or laptop through a web page the frame serves itself, with no app and no cloud.

**Have a Memento frame?** Read the [user guide](https://stdstijn.github.io/memento/).

## How it works

- **Short button press:** the light fades white to show the frame is on; nothing else happens.
- **Hold the button until the light turns green (about 1 second):** shows the next photo. The frame
  also does this on its own every 6 hours by default (3, 6, 12 or 24 h can be chosen on the web
  page), with optional quiet hours at night.
- **Hold the button until the light turns blue (about 5 seconds):** starts the frame's Wi-Fi network
  and a web page at
  `http://memento.home.arpa`. There you pick a photo, crop and preview it exactly as the panel will
  show it, and upload it. You can also give photos a caption, delete them, show one now or pick the
  next one, and install a new firmware.
- An RGB light in the case shows what the frame is doing, and a low battery stops the photo changes
  until it is charged.
- Photos live on the microSD card. The frame sleeps the rest of the time.

<p align="center">
  <img src="docs/images/portal-photos.jpg" width="250" alt="The Photos tab: the photo on the frame and the collection">
  <img src="docs/images/portal-editor.jpg" width="250" alt="The editor: a photo dithered to the panel's seven colors">
  <img src="docs/images/portal-frame.jpg" width="250" alt="The Frame tab: battery, round, interval and quiet hours">
</p>

The web page on a phone: the photos, the editor that shows the photo as the panel will, and the frame's
settings. More screens are in [`docs/images/`](docs/images/).

## Hardware

- [Soldered Inkplate 6COLOR](https://soldered.com/products/inkplate-6color-e-paper-display) (ESP32,
  600 × 448 e-paper with 7 colors)
- a microSD card (FAT32 recommended, exFAT also works)
- a single-cell LiPo battery on the board's battery connector; the frame uses an Adafruit 258
  (PKCell LP503562, 3.7 V, 1200 mAh, JST plug)
- a 5 mm diffused common-cathode RGB LED on the board's GPIO pads: red on IO26, green on IO25,
  blue on IO4, each through a series resistor chosen for your LED, cathode to GND
- optional printable case parts and a desk stand in [`case/`](case/), with the LED's light line

## Build and flash

Install [PlatformIO](https://platformio.org), then:

```sh
pio run -e memento_app -t upload    # build and flash the firmware
pio device monitor -b 115200        # watch the log
pio test -e native                  # unit tests on the host
```

Run the `pio` commands one after another: the environments share build metadata. `memento_poc` is a
separate hardware bring-up program.

After the first flash over USB, a later firmware can also be installed from the portal (Frame tab,
Help, Firmware update) with `.pio/build/memento_app/firmware.bin`. To update a frame that is far
from a USB cable:

1. Build on a clean, tagged commit, so the version reads like `v1.0.1` and not `-dirty`.
2. Install that build through the portal on your own board first, then check a timer wake, a short
   press and a long press into the portal. The rollback only catches a firmware that crashes before
   its first sleep; one that sleeps fine with a broken wake or portal cannot be replaced remotely.
3. Send `.pio/build/memento_app/firmware.bin`, never the `memento_poc` build.
4. Ask for the Version line under Help, Details afterwards.

If you have [just](https://github.com/casey/just) installed, `just` lists shortcuts for the same
commands and for the web and tool tests; `just check` runs everything before a commit.

## Photos from a PC

[`tools/prepare_images.py`](tools/prepare_images.py) turns photos into the files the frame can show,
which you can copy to the card or upload through the web page.

## Documentation

How to use the frame (the button, the light, the web page, the battery and updates) is in the
user guide, [`docs/index.md`](docs/index.md).

How the firmware is built, the file formats on the card and the design decisions are in
[`ARCHITECTURE.md`](ARCHITECTURE.md). What changed in each version is in
[`CHANGELOG.md`](CHANGELOG.md).

## License

MIT, see [`LICENSE`](LICENSE). The case parts in [`case/`](case/) are derived from Soldered's
hardware design and keep its TAPR Open Hardware License.

The firmware includes InkplateLibrary (LGPL-3.0), the Arduino core for the ESP32 with ESP-IDF, and
the Embedded Template Library, each under its own licence.
