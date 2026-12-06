# Memento

A battery-powered e-paper photo frame for the Inkplate 6COLOR. It shows one photo at a time from a
shuffled collection, changes it every few hours or on a button press, and sleeps in between. Photos
are added from a phone or laptop through a web page the frame serves itself, with no app and no cloud.

## How it works

- **Short button press:** shows the next photo. The frame also does this on its own every 6 hours.
- **Hold the button for 3 seconds:** starts the frame's Wi-Fi network and a web page at
  `http://memento.home.arpa`. There you pick a photo, crop and preview it exactly as the panel will
  show it, and upload it. You can also see the photos and delete them.
- Photos live on the microSD card. The frame sleeps the rest of the time.

<p>
  <img src="docs/images/portal-photos.jpg" width="250" alt="The Photos tab: the photo on the frame and the collection">
  <img src="docs/images/portal-editor.jpg" width="250" alt="The editor: a photo dithered to the panel's seven colors">
  <img src="docs/images/portal-frame.jpg" width="250" alt="The Frame tab: battery, round, interval and quiet hours">
</p>

The web page on a phone: the photos, the editor that shows the photo as the panel will, and the frame's
settings. More screens are in [`docs/images/`](docs/images/).

## Hardware

- [Soldered Inkplate 6COLOR](https://soldered.com/products/inkplate-6color-e-paper-display) (ESP32,
  600 × 448 e-paper with 7 colors)
- a microSD card (FAT32 recommended) and a Li-ion battery
- optional printable case parts and a desk stand in [`case/`](case/)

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
Firmware update) with `.pio/build/memento_app/firmware.bin`.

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

MIT, see [`LICENSE`](LICENSE).
