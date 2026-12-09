# Changelog

Versions are git tags; the boot log and the portal's Details show `git describe`, so a build after a
tag reads like `v1.0.0-3-g<hash>`.

## v1.1.0 (2026-12-09)

**Changed**

- The button is a ladder, and the light says when to let go: a tap only fades the light white (the
  frame is on); held until the light turns green (about 1 s) it shows the next photo; held until
  blue (about 5 s, was 3 s) it starts the portal.
- A tap keeps the sleep timer running, so checking the frame does not put off the next photo.
- In the battery hold a press turns the light amber at once, instead of green or blue first.
- A power-on is dark; the first boot of a new firmware fades the light white once instead of the
  rainbow, which did not show reliably at power-on (USB plugged in, or switched on again quickly).
- The screen messages, the portal page and the user guide say which colour to hold the button
  until. The guide calls I/O the main switch: leave it on.

## v1.0.0 (2026-12-07)

The first release: the frame as it ships, plus firmware updates through the portal.

**Added**

- Firmware update from the portal (Frame tab). The image is written to the second app slot; it stays
  only once it reaches its first deep sleep, otherwise the bootloader starts the previous firmware
  again and the page shows that the update was rolled back.
- The build's version and time in the boot log and in Details, and when the running firmware was
  installed through the portal.
- The sleep sheet and the exit screen name the photo picked with Show next.
- The bring-up firmware (`memento_poc`) shows every status LED colour and effect.

**Changed**

- The access point moved from `192.168.4.1` to `192.0.2.1`, so Android opens its sign-in pop-up. The
  page is still at `http://memento.home.arpa`.
- The page tells you to turn off mobile data before opening it in a browser.
- Previews are 4-bit palette PNGs of at most 136 KB, and a thumbnail that is too big is shrunk
  instead of dropped.
- Status LED: red on IO26 and green on IO25, to match the wiring.
- Case: bezel and back shell v3.

**Upgrading from v0.1.0**

- Flash once over USB: the partition table changed to two app slots (`ota_nofs_4MB.csv`). Later
  versions can be installed from the portal.
- The state format is unchanged (version 8): the interval, quiet hours and shuffle progress are kept.
  Photos, captions, thumbnails and `wifi.txt` are never touched by an update.

Known limitations and unverified behavior are listed in [ARCHITECTURE.md](ARCHITECTURE.md), section 7.

## v0.1.0 (2026-12-02)

The first complete frame, tagged `v1.0` until the release of v1.0.0; builds from that time report
`v1.0-…`.

- Photo cycle: one photo from a shuffled collection on the timer (3, 6, 12 or 24 h) or a short
  press, deep sleep in between.
- State in two checksummed slots on the card; problem messages on the panel for a missing card, a
  broken photo or a portal that cannot start.
- Captive portal on a long press: upload photos converted and dithered in the browser, thumbnails
  and previews, captions, delete, Show now and Show next, clock, interval and quiet hours.
- Battery percentage and a low-battery hold; RGB status LED.
- `tools/prepare_images.py` for preparing photos on a PC; printable case parts.
