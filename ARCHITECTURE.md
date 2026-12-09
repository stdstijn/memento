# Memento: architecture

How the firmware is built and why, for someone who knows embedded C++ but not this project.
Anything not measured is marked *unverified*.

## 1. Overview

Memento is a battery-powered e-paper photo frame. It shows one photo from a shuffled collection,
changes it on a slow timer or a button press, and sleeps in between. Photos are added through a web
page that the frame serves itself (its own Wi-Fi network), so there is no app and no cloud.

| Part | Notes |
|---|---|
| Board | Soldered Inkplate 6COLOR: ESP32 with PSRAM, 600 × 448 e-paper with 7 colors, no partial refresh |
| Storage | microSD, FAT32 recommended (exFAT also works) |
| Input | the board's wake button; a tap, a short press (held until the light turns green, 1 s) and a long press (until blue, 5 s) are told apart by how long it is held |
| Light | a common-cathode RGB LED in the case on IO26 (red), IO25 (green) and IO4 (blue), driven by LEDC |
| Power | single-cell LiPo; the firmware reads its voltage and turns it into a percentage (curve not yet calibrated) |
| Stack | Arduino framework on PlatformIO (`espressif32@8.0.0`), InkplateLibrary 11.2.1, ETL, C++ gnu++20 |

PlatformIO environments: `memento_app` (the firmware), `memento_poc` (a separate hardware bring-up
program) and `native` (unit tests on the host).

### What a wake does

| Wake | Result |
|---|---|
| Power-on, reset button, watchdog reset, unknown | sleeps again; the panel is not changed |
| Timer (default 6 h) | shows the next photo |
| Button, tap | the light fades white, nothing else; the frame sleeps what is left of its timer |
| Button, held until green (1 s) | shows the next photo |
| Button, held until blue (5 s) | after the release, starts the portal: Wi-Fi network and web page. The panel is not changed |
| Button, in the battery hold | the light fades amber at once, nothing else |

- A refresh takes about 30 s and is the only thing that changes the panel.
- Photos are shuffled with a shuffle bag: every photo once per round, then a new round.
- On a button wake the frame shows a short message when the card or a photo cannot be read, or when
  there are no photos yet.

**The guaranteed-sleep rule.** Every wake ends in deep sleep and nothing may hang without the
watchdog covering it. `MementoApplication::go_to_sleep` is the only function that enters deep sleep,
and every error path returns to the code that calls it.

### Repository layout

| Path | Content |
|---|---|
| `src/` | entry points: `main.cpp` (firmware), `hardware_diagnostics.cpp` (bring-up) |
| `lib/memento/application/` | wake flow, wake and error policy, portal and upload routes |
| `lib/memento/{image,state,portal}_logic/`, `*_device/` | the domains: portable code and board-backed code |
| `lib/memento/hardware/`, `core/` | board wrappers; types shared by two or more domains |
| `web/` | the portal's browser code, embedded in the firmware |
| `tools/prepare_images.py` | PC tool that makes display-ready photos |
| `test/` | native unit tests: one Unity program in `test_native/`, with a folder per domain |
| `case/` | the printed case parts (STEP) with their documentation |

## 2. Architecture

### 2.1 Domains and rules

```mermaid
flowchart TD
    web["web: the page in the browser"] -. HTTP routes .-> application
    application --> domains
    application --> hardware
    subgraph domains["domains, never using each other"]
        image
        state
        portal
    end
    domains --> hardware
    domains --> core
    hardware --> core
```

An arrow means "may use". Each domain is a `_logic` library (portable) and a `_device` library
(board-backed) that uses it.

| Domain | Owns |
|---|---|
| **application** | coordinates the others; wake modes and their policy; watchdog and sleep; the portal routes |
| **image** | the photo collection, shuffle bag and display BMP contract; scanning, loading and storing photos |
| **state** | the on-card state record and its two-slot store |
| **portal** | session end rules and `wifi.txt` parsing; the access point, DNS and web server |
| **hardware** | wrappers for display, SD, power and watchdog, button, battery and status LED; knows nothing about photos or state |
| **core** | only types used by at least two domains; no policy |
| **web** | browser code; talks to the device only through the HTTP routes |

- image, state and portal may use `hardware` and `core`, never each other; `hardware` may use only `core`.
- The application is the only place that knows several domains. A library never decides what the
  user sees.
- `_logic` libraries have no Arduino or ESP-IDF calls and are tested on the host. The `native`
  environment compiles an explicit source list in `platformio.ini`, so add a new portable source there.

### 2.2 The wake flow

`main.cpp` calls `setup()` and then `run()`; `run()` never returns.

```mermaid
flowchart TD
    wake([wake]) --> setup["setup: wake reason, tap, short or long press"]
    setup --> mode{mode_for_wake}
    mode -- "timer, short press" --> cycle["Cycle: next photo, refresh, save state"]
    mode -- "long press" --> portal["Portal: Wi-Fi and page until Done, a press or a time limit"]
    mode -- "power-on, reset, unknown, tap, press in the hold" --> sleeponly[Sleep only]
    portal -- "Show now" --> cycle
    cycle --> problem["problem message, button wakes only"]
    portal --> problem
    problem --> sleep(["go_to_sleep: deep sleep, timer and button armed"])
    sleeponly --> sleep
    cycle -. "hang: watchdog reset" .-> sleeponly
    portal -. "hang: watchdog reset; new firmware: restart" .-> sleeponly
```

Every path ends in `go_to_sleep`: a hang becomes a reset, and a reset wakes as sleep only.

1. `setup()` reads the wake reason; a button wake lights white at once, or amber when the frame
   remembers the battery hold.
2. It arms the 120 s watchdog and initializes the display (no refresh). A failure of either turns
   the wake into a sleep-only wake.
3. On a button wake it follows the press (`follow_button`). A frame already in the battery hold
   (the saved flag, copied to RTC memory as `remembered_hold`) reads the battery and, still in the
   hold, fades the amber and stops; a hold that has ended turns the light white and clears the RTC
   copy. Otherwise the ladder counts from the app's start: let go before 1 s is a tap (the white
   fades), green at 1 s means a short press (a green fade at the release), blue at 5 s a long press.
   Most taps are over before the first check.
4. `mode_for_wake` picks the mode (2.3). A long press waits up to 10 s for the release. For the
   cycle and portal modes and a power-on it mounts the SD card.
5. `run()` runs the mode, shows a problem message if the policy allows (2.5), and calls
   `go_to_sleep`. A button wake that does not cycle (a tap, a press in the hold) sleeps what is left
   of the timer armed for the previous sleep (`remaining_sleep_seconds`, at least 60 s), so checking
   the frame does not put off the next photo; the power manager keeps that planned wake in RTC
   memory.
6. `go_to_sleep` powers the SD card down, waits up to 60 s if the button is still held (a held
   button would wake the chip at once), sets the timer and button wakes, disarms the watchdog and
   enters deep sleep. The interval comes from the saved state, or the 6 h default; a portal reads
   the state again when it ends, so a new interval from the page applies to that sleep. With quiet
   hours saved, a sleep that would end inside them is stretched to their end (`quiet_hours.cpp`);
   without a time-zone rule or a set RTC the interval stays as it is.

**Cycle:** load the state, list `/memento/images`, show the "no photos" message on a button wake if
there are none, reconcile the state with the listing, take the photo picked in the portal (next
image id) or else draw the next photo from the shuffle bag, load the BMP and refresh the panel, then
save the state. The state is saved only after the refresh succeeded; if the save fails it is only
logged, and a later cycle may repeat the photo. A picked photo counts as shown for the round and is
used once: one that is gone is skipped, and one that fails to load is cleared and saved, so a broken
file cannot fail every later wake.

**Status LED:** white means the frame is listening: while the button is held, fading out after a
tap, and once at the first boot of a new firmware. Green at 1 s and blue at 5 s say "let go now" for
a photo or the portal; a short press ends in a green fade. One amber fade when the battery hold
refuses a press (instead of the ladder), slow blue breathing while the portal runs, red blinking
while a problem is drawn on the panel. A power-on and timer wakes stay dark, and the LED is turned
off and its pins released before every sleep.

**Battery hold:** right after loading the state the cycle reads the battery percentage
(`battery_curve`, in `hardware`) and decides the hold (`battery_hold_after` in `wake_policy`, pure
and tested): it starts at 15% or below and ends at 30% or above, and a reading that is not a battery
(USB power only) never holds. The cycle that starts the hold shows the next photo as usual with
"Please charge" in a small label in the bottom-right corner and saves the flag, so the frame keeps a
photo on the panel while it waits. While the hold lasts, cycles stop there without a refresh and sleep
the normal interval; the first cycle above 30% shows a photo without the label and clears the flag.
The portal is held too, because Wi-Fi would drain the battery further. A press while the hold is on
fades amber at once and sleeps, without green or blue: the RTC copy of the flag tells the press,
and a fresh reading at the press ends the hold once the battery is back at 30%. Without that copy
(after a power loss, until the next load of the state) the cycle and the portal decide from the
card's flag as before: green or blue, then amber.

**Portal:** check the card, remove stale upload files, list the images, arm the restart backstop,
start the access point, DNS and web server, then loop: feed the watchdog, serve one DNS and one
HTTP request, sample the button, ask whether the session ends. Afterwards stop Wi-Fi.

### 2.3 Wake modes

| Wake reason | Button | Mode |
|---|---|---|
| Timer | any | Cycle |
| Button | tap | Sleep only (what is left of the timer) |
| Button | short | Cycle |
| Button | long | Portal |
| Button | none (refused in the battery hold) | Sleep only (what is left of the timer) |
| Power-on, watchdog reset, unknown | any | Sleep only |

`mode_for_wake` is a pure function with native tests. A software restart (including the restart
backstop) counts as unknown, so it sleeps instead of resuming whatever was running. A power-on reads
the saved interval for its sleep (`reads_saved_interval`); the other sleep-only wakes sleep the 6 h
default without touching the card, because after a reset the card may be what hung. The one
exception is the first boot of a firmware installed through the portal (4.3): it runs as a power-on
whatever the reset reason, so it fades the light white once, sleeps the saved interval and leaves
the photo.

### 2.4 Safety nets

| Net | Covers | How |
|---|---|---|
| Cycle watchdog | any hang in a wake | the ESP-IDF task watchdog, armed in `setup()` for 120 s with panic; the portal loop and the upload, firmware and photo routes feed it; a reset becomes a sleep-only wake |
| Firmware rollback | an updated firmware that crashes | a firmware installed through the portal stays pending until `go_to_sleep` confirms it; any reset before its first sleep makes the bootloader start the previous one |
| Restart backstop | a portal loop that hangs | a one-shot timer of 35 min started before the portal; it restarts the chip |
| Session limits | a portal left open | ends after 10 min without a request, 30 min in total, a button press, Done or Show now on the page |
| Release waits | a stuck button | 10 s at portal start; 60 s at sleep, then only the timer wake is armed |
| One sleep function | a path that forgets to sleep | `go_to_sleep` is the only caller of deep sleep |

A hung panel refresh waits on the library's busy pin without a timeout, so only the watchdog covers
it; a new refresh path must run with the watchdog armed.

### 2.5 Problems shown to the user

The application classifies the failures a user can act on; the libraries keep returning `bool` or
`etl::expected`. `FrameProblem` (`error_policy.hpp`) has four values: `CardUnreadable`,
`PhotoUnreadable`, `PortalNoCard`, `PortalNoWifi`.

- `should_show_problem` and `problem_lines` are pure and tested. A problem is shown only on a button
  wake (a timer wake would replace the photo with text) and not again while it is still on the
  panel. The text is at most three lines of 32 characters and never holds the Wi-Fi password.
- The last problem and the wake it happened in are kept in ESP32 RTC memory: it survives deep sleep
  and is lost on power loss. Whether it survives a watchdog reset is *unverified*.
- A successful photo cycle clears the record; starting the portal clears a portal problem.
- The portal shows the earlier problem as `last_problem` in `/api/status`.
- A failed state save, a failed display and a watchdog recovery are not problems; they stay in the log.

## 3. On-card formats

Everything lives under `/memento/` on the card. There is no manifest or database: the files are the data.

| Path | What |
|---|---|
| `images/<id>.bmp` | one photo; the files in this folder are the collection |
| `images/<id>.tmp` | an upload in progress; never listed, removed at the next portal start |
| `thumbs/<id>.jpg` | optional thumbnail of a photo for the portal's list; not part of the collection |
| `thumbs/<id>.png` | optional preview of a photo for the portal's photo sheet; not part of the collection |
| `thumbs/<id>.tmp` | a thumbnail or preview upload in progress; never served, overwritten by the next upload of that id |
| `captions/<id>.txt` | optional caption of a photo (one line of UTF-8); not part of the collection |
| `captions/<id>.tmp` | a caption being saved; never served, overwritten by the next save of that id |
| `state_a.bin`, `state_b.bin` | the two slots of the state record |
| `wifi.txt` | optional portal network name and password |

Other files are ignored. A blank card works; the image folder is created, the thumbnail folder at
the first thumbnail upload and the caption folder at the first caption. Deleting both state files only resets the shuffle progress.

### 3.1 Photos

- **Id:** the file name without `.bmp`, 1 to 16 characters from `[a-z0-9]`. Ids are sorted bytewise;
  up to 1000 photos are used (the 1000 smallest ids if there are more).
- **Listing** reads the folder, not the files. A damaged photo is found when it is shown.
- **Display BMP:** pre-dithered, the device never converts. 600 × 448, 24-bit (B, G, R), bottom-up,
  uncompressed, 54-byte header, no row padding, exactly 806,454 bytes. Every pixel must be one of
  the seven panel colors: black `000000`, white `FFFFFF`, green `00FF00`, blue `0000FF`, red `FF0000`,
  yellow `FFFF00`, orange `FF8000`. The full header rules are in `display_bmp.cpp`.

### 3.2 The state record

One 244-byte record, written alternately to two slots; integers are little-endian. The table is
also in `state_codec.hpp`.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `0x4D454D4F` |
| 4 | 2 | version (currently 8) |
| 6 | 2 | reserved (zero) |
| 8 | 4 | sequence number |
| 12 | 4 | interval seconds (0 means the 6 h default) |
| 16 | 1 | low-battery hold (1 while cycles stop refreshing) |
| 17 | 1 | quiet hours start (local hour, 0 to 23) |
| 18 | 1 | quiet hours end (equal to the start for none) |
| 19 | 1 | reserved |
| 20 | 17 | current image id (`[a-z0-9]`, NUL terminated) |
| 37 | 3 | reserved |
| 40 | 17 | next image id (`[a-z0-9]`, NUL terminated; empty when none was picked) |
| 57 | 3 | reserved |
| 60 | 125 | shown images: one bit per sorted photo index |
| 185 | 3 | reserved |
| 188 | 48 | time-zone rule (POSIX `TZ`, NUL terminated; empty when unknown) |
| 236 | 4 | collection fingerprint |
| 240 | 4 | CRC-32 of bytes 0 to 239 |

- **Fingerprint:** a CRC-32 of the sorted ids. Progress refers to photos by sorted index, so on a
  mismatch (a file added or removed on a PC) the round restarts once. The portal updates the bits and
  the fingerprint together when it adds or deletes a photo, so its changes keep the round.
- **Load:** if both slots are valid the newer sequence number wins; if one is valid it is used; if
  none is valid the defaults are used (nothing shown, 6 h). A record of an older version or size
  counts as invalid, so a firmware with a new version starts once from the defaults.
- **Save:** write the missing, invalid or older slot with the next sequence number, sync, read it back
  and verify. A power loss mid-write damages at most that slot. The panel and the state cannot be
  updated atomically: a loss between the refresh and the save shows a photo again later.
- **Versions:** another version is rejected and the state resets; there is no migration.

### 3.3 `wifi.txt`

Optional; replaces the portal's default network name and password. The firmware never writes it.

```
NetworkName
password123
```

Line 1 is the name (1 to 32 bytes), line 2 the password (8 to 63 printable ASCII characters). LF or
CRLF endings and a byte-order mark are accepted. A missing, oversized (over 128 bytes) or invalid
file makes the portal use the firmware defaults and logs why. The password is never logged or shown.

### 3.4 Thumbnails and previews

- **What:** the thumbnail is a JPEG of the dithered photo at 300 × 224 (half the panel), about
  15–25 KB, at most 32 KB, for the portal's list. The preview is the dithered photo pixel for pixel
  as a 600 × 448 PNG, at most 136 KB, a fast stand-in for the BMP in the portal's photo sheet. The
  frame works without either.
- **Path** derived from the id, so it costs no RAM per photo. The wake-time listing does not read
  `thumbs/`, and neither file is part of the collection fingerprint or the state record.
- **Made off the device:** by the page when a photo is uploaded, or by `tools/prepare_images.py` next
  to the BMPs. The device decodes nothing; on upload it checks only the size and the start and end
  markers (`thumbnail.cpp`): JPEG `FF D8 FF` … `FF D9`, PNG signature … IEND chunk. Files copied to
  the card are served as they are.
- **Lifetime:** deleting a photo in the portal removes its thumbnail and preview too, best effort.
  One left behind by a photo deleted on a PC is never served (the photo must exist) and is replaced
  when the id is used again.

### 3.5 Captions

- **What:** one short line per photo, written by the user in the portal. The file holds only the
  caption's bytes: 1 to 100 bytes of valid UTF-8, no control characters (so no line break) and no
  space at either end (`caption_text.cpp`). A file that breaks this, for example edited on a PC, is
  treated as no caption.
- **Own folder,** not `thumbs/`, because a caption cannot be made again; `thumbs/` can be deleted.
- **Path** derived from the id. Not part of the collection fingerprint or the state record, and the
  wake-time listing does not read the folder.
- **Saving** writes `<id>.tmp` and renames it over the old caption, so a power loss leaves the old
  caption, the new one, or (between removing the old file and the rename) none, never half a line.
- **Lifetime:** like a thumbnail; deleting a photo in the portal removes its caption, best effort.

## 4. The portal

A Wi-Fi access point, a DNS server and a small web server that run only during a portal session.
The page and its scripts are embedded in the firmware; photo conversion happens in the browser.

A session from a phone, with the routes of 4.2:

```mermaid
sequenceDiagram
    participant P as Phone
    participant F as Frame
    Note over F: long press: access point, DNS, web server
    P->>F: join the frame's Wi-Fi (WPA2)
    P->>F: connectivity check (DNS answers 192.0.2.1)
    F-->>P: redirect to http://memento.home.arpa/
    P->>F: GET / and /api/status, /api/images
    P->>F: POST /api/time (the phone's clock)
    Note over P: pick, crop and dither a photo
    P->>F: POST /api/images (display BMP)
    F-->>P: checked and stored
    P->>F: POST /api/thumbs/{id}, /api/previews/{id}
    P->>F: POST /api/finish (Done)
    Note over F: Wi-Fi off, deep sleep
```

### 4.1 Network

- WPA2 access point at `192.0.2.1`, with the credentials from `wifi.txt` or the firmware defaults.
- DNS answers every name with that address. The page is at `http://memento.home.arpa/`; any other
  path redirects there, which makes a phone offer a sign-in pop-up. The Android pop-up cannot pick
  files, so the page tells the user to turn off mobile data and open the address in a normal
  browser: with mobile data on, a browser sends its requests over the mobile network and never
  reaches the frame.
- `web/` files are embedded with `board_build.embed_files` and sent from flash with `no-store`;
  `web/inline_assets.py` first puts the stylesheets and scripts inline in the page, so it loads in
  one request.
  Nothing is loaded from outside.
- The WPA2 password is the only protection: no HTTPS, no login.

### 4.2 Routes

| Route | Purpose |
|---|---|
| `GET /` | the page, with its stylesheets and scripts inline |
| `GET /api/images` | JSON array of the sorted ids |
| `GET /api/status` | JSON: the collection (`count`, `max`, `shown`, `current` (the photo on the panel), `next` (the photo picked to come next, or null)), the settings (`interval_seconds`, `quiet` (`{start, end, rule}` with local hours and the POSIX time-zone rule, or null when off)) and the device (`rtc_epoch` (the RTC in UTC seconds, null when not set), `battery_mv` (for calibration), `battery_percent` (null without a battery), `battery_hold` (the saved low-battery hold), `sd_free_bytes`, `network`, `version` (the build's `git describe`), `built` (its build time in UTC), `updated` (when it was installed through the portal, UTC seconds; null for a firmware flashed over USB), `update_failed` (the last firmware installed here was rolled back), `last_problem`) |
| `GET /images/<id>.bmp` | the display BMP |
| `GET /thumbs/<id>.jpg` | the photo's thumbnail; 404 when the photo or its thumbnail is missing; cached for 30 days (below) |
| `GET /previews/<id>.png` | the photo's preview; 404 when the photo or its preview is missing; cached for 30 days (below) |
| `DELETE /api/images/<id>` | removes a photo and updates the state |
| `GET /captions/<id>.txt` | the photo's caption as `text/plain; charset=utf-8`, sent with `no-store`; 404 when the photo or its caption is missing |
| `POST /api/captions/<id>` | saves the photo's caption (plain UTF-8 text; 400 when it breaks the caption rule, 404 when the photo is missing); an empty body removes it; answers `saved` or `removed` |
| `POST /api/images` | uploads one display BMP (multipart) |
| `POST /api/thumbs/<id>` | uploads the thumbnail of an existing photo (multipart, replaces an older one) |
| `POST /api/previews/<id>` | uploads the preview of an existing photo (multipart, replaces an older one) |
| `POST /api/firmware` | installs a firmware image (multipart, below); answers `updated` (then the frame restarts into it), 400 when it is no firmware image or too big, 500 when the flash write failed |
| `POST /api/finish` | answers, then ends the session like a button press (the page's Done button) |
| `POST /api/time` | sets the board's RTC to the phone's time (plain UTC seconds); JSON answer `was_set`, `offset_seconds` (the RTC minus the phone before setting), `was_lost` (unset although a time-zone rule is saved: the clock lost its time, likely a flat coin cell) |
| `POST /api/interval` | saves the interval between photos (plain seconds: 10800, 21600, 43200 or 86400, that is 3, 6, 12 or 24 h; anything else is 400); answers `saved` |
| `POST /api/quiet` | saves the quiet hours: `off`, or the start hour, end hour and POSIX time-zone rule separated by spaces (`22 7 STD-1DST,M3.5.0,M10.5.0/3`; hours below 24 and different, a rule of 1 to 47 characters from letters, digits and `+-:,./<>`; anything else is 400); answers `saved` |
| `POST /api/next` | picks the photo the next cycle shows (its id as plain text; 400 for an invalid id, 404 when it is not on the card); answers `saved` |
| `DELETE /api/next` | clears the picked photo; answers `cleared` |
| `POST /api/show` | Show now: saves the photo as the pick like `POST /api/next` (replacing another pick; same errors), answers `showing`, then ends the session; the frame runs a normal cycle with it before it sleeps |
| anything else | 302 redirect to the page |

Thumbnails and previews carry `Cache-Control: private, max-age=2592000` and an `ETag` of the file
size (the card has no reliable file dates); a request whose `If-None-Match` matches is answered 304
without data. The page, its scripts, the list and the status are sent with `no-store` (they change
with a firmware update or a delete); the display BMP carries no cache header.

The page sends the phone's time once when it opens. The frame reads its RTC (the board's PCF85063A)
before setting it, so every portal open logs how far the clock drifted since the last one (`RTC was
3 s behind; set to …`, or `RTC was not set`). Every wake also logs the RTC's time after the display
starts (`RTC time 2026-11-28 21:40:12 UTC`, or `RTC not set`). The RTC, the log and the status keep UTC.
Only the quiet hours need local time: the page sends a POSIX `TZ` rule it derives from the phone, and
the frame sets `TZ` just around one `localtime_r` call, because the Inkplate library's RTC epoch
functions convert through `TZ`. The wake schedule still runs on the deep-sleep timer.

Errors are plain text with a status code (400, 404, 409, 507, 500). Every route registers through
`CaptivePortal::on`, which records the request time for the idle exit. Deleting the last photo is
allowed.

### 4.3 Uploads

The device converts nothing. The file name must be `<id>.bmp` with an unused valid id and the
collection must not be full. The body is written to `<id>.tmp`; at the end the whole file is read back
and checked (size, header, every pixel), then renamed to `<id>.bmp`. A failure removes the temp file,
so a half-written photo never appears. The state is then updated so the shuffle round continues. The
server handles one request at a time, so a stalled upload ends in a watchdog reset, which was accepted
because the frame then sleeps and the temp file is removed at the next portal start.

A thumbnail and a preview are separate requests after their photo. They must be multipart, because
the library turns a raw body into a `String`, which stops at the first zero byte. Each is written to
`thumbs/<id>.tmp`, checked and renamed over any older `<id>.jpg` or `<id>.png` (SdFat's rename does
not replace, so the old file is removed first). A rejected or failed one leaves the photo as it is,
only without that picture.

A firmware image (`.pio/build/memento_app/firmware.bin`) is written while it arrives to the app slot
that is not running (`firmware_route`, the Arduino `Update` library; the flash has two 1.94 MB slots,
`ota_nofs_4MB.csv`). At the end the library checks the image and sets it to boot; a failure, a
dropped connection or more than 10 minutes leave the running firmware active. The LED is steady
blue while it arrives and blinks red for 3 s when it was not installed. After `updated` the
session ends and the frame restarts (not deep sleep: RTC memory would carry the old firmware's
problem record). The new firmware stays pending until its first sleep (2.4), and its first boot
changes nothing on the panel (2.3). Only someone on the frame's Wi-Fi can upload, and the image is
not signed. The partition table itself changes only over USB.

### 4.4 Conversion in the browser

`web/js/convert.js` (no DOM, tested in Node) and `web/js/editor.js`: the photo is decoded with its EXIF
orientation, drawn on a 600 × 448 canvas with Fit, Fill, zoom and drag, dithered to the seven panel
colors with serpentine Floyd-Steinberg, and encoded as a display BMP. The preview shows the dithered
result, so it is exactly what the panel will show. Converted photos are named by the upload time in
base 36, so newer photos sort last. Photos can also be made on a PC with `tools/prepare_images.py` and
uploaded or copied to the card.

The page makes the thumbnail from the dithered pixels, or a picked display BMP decoded by the
browser, by averaging each 2 × 2 block itself (`averageHalf`; canvas scaling turns the dither into
coloured noise) and encoding the 300 × 224 result with `canvas.toBlob('image/jpeg', 0.75)`. It
writes the preview itself as a palette PNG of the seven colour indices (`encodePalettePng`, using
the browser's `CompressionStream`); the browser's own canvas PNG stores full colour and is about
five times larger. Both are uploaded only after their photo was stored; a browser without
`CompressionStream` uploads no preview.

Pictures are fetched one after another, because the server handles one request at a time: the list
shows a placeholder per photo and then queues the preview of the photo on the frame (the picture
above the gallery) and that photo's thumbnail; every other tile queues its thumbnail once it comes
within about one screen of the view, so a long collection costs only what is scrolled to. Opening a
photo's sheet shows its thumbnail at once and puts its preview at the front of the queue; a loaded
preview is kept for the session. A newer list drops the waiting thumbnails of an older one.

### 4.5 Session limits

A session ends on the first of: a button press, Done on the page (`POST /api/finish`), Show now
(`POST /api/show`), an installed firmware (`POST /api/firmware`, then a restart), 30 min after the
start, or 10 min without an HTTP request. After Show now the
watchdog is fed once more and a normal cycle runs before the sleep (`run_cycle_after_portal`); it
takes the pick like any cycle, so a photo that fails to load is dropped and the frame still sleeps.
The finish routes answer first; Wi-Fi then goes off,
so the page treats a lost connection after Done as finished too. Every request that reaches a route counts as activity, including captive-portal probes and
upload chunks, so a laptop that probes every few seconds keeps the idle timer from expiring and the
session then ends only on a press or the 30 min cap.

## 5. Decisions

| Decision | Why |
|---|---|
| The files on the card are the collection; no manifest or index | A manifest and the files drifted apart, and an index-and-cache design was too big to review. Listing the folder is cheap next to the photo load and the refresh |
| State on the SD card in two checksummed slots, not NVS | It must survive power loss, the card is needed anyway, and a loss mid-write damages at most one slot |
| Shuffle bag | A random pick per wake repeats photos too often with a small collection |
| Progress resets when the file set changes; the portal keeps it | Progress is by sorted index, so it is only valid for one file set |
| No state migration | Migration code for a 244-byte record is not worth its risk. A firmware with a new state version starts from the defaults: the round restarts, and the interval and quiet hours must be set again; photos, captions, thumbnails and `wifi.txt` are untouched. Since a frame is in use, a release that changes the version says so in `CHANGELOG.md` |
| Display-ready BMPs, converted in the browser | The preview is the exact stored file, the device needs no image decoder, and an upload takes a few seconds. It replaced an earlier plan to convert on the device |
| The wake timer is the ESP32 deep-sleep timer | No time synchronization is needed. The cost: an absolute schedule is lost after power loss |
| One button, told apart by press duration | No extra hardware |
| A captive portal instead of an app | Nothing to build or install; any browser works |
| Access point at `192.0.2.1`, page at `memento.home.arpa` | Android drops its captive-portal check when the probe resolves to a private address such as the default `192.168.4.1` (no pop-up); `192.0.2.0/24` is reserved for documentation (RFC 5737) and never routed. `home.arpa` is reserved for home networks and not forced to HTTPS |
| No DHCP option 114 (RFC 8910 captive-portal API) | Android ignores an `http://` API address ("Invalid captive portal API protocol: http", measured on a Samsung S24, Android 16); the frame cannot get a certificate phones trust for `memento.home.arpa` or `192.0.2.1` |
| Default credentials in the firmware, optional `wifi.txt`, never written by the device | Changeable without reflashing; deleting the file is the recovery; security is deliberately light |
| No panel message when the portal starts | A refresh takes too long; the Wi-Fi network appearing is the signal. A failed start is the exception (2.5) |
| The status LED uses LEDC's hardware fades; a timer only turns a breath around or toggles a blink | Effects keep running while a refresh blocks the main loop. The ESP32 cannot stop a fade, so the LED waits for one to end before it changes or turns off |
| Sleep-only wakes still initialize the display | A reset can leave the SD card powered; initialization switches it off |
| Problems are shown on button wakes only; the record is in RTC memory | A timer wake would replace a decorative photo with text; the card may be the failing part, so nothing is written to it |
| Arduino framework with the Inkplate library, not the ESP-IDF component | Better maintained, and it wraps the board's peripherals |
| The platform is pinned (`espressif32@8.0.0`) | It no longer follows the global install; the newer framework starts the task watchdog itself, so the firmware reconfigures it |
| Thumbnails and previews are made by the browser or the PC tool and stored as `thumbs/<id>.jpg` and `.png` | The device cannot decode or scale photos cheaply; a path from the id needs no index, and keeping them out of the collection leaves the wake path untouched |
| Firmware updates through the portal, with the bootloader's rollback; no signature, no button confirmation | The frame lives far from a USB cable. Only the frame's own Wi-Fi reaches the route; rollback covers a build that crashes before its first sleep, but not one that sleeps fine with a broken wake or portal, so every build is tried on a board first |
| Not built: HTTPS, accounts, a settings page, keeping originals | Not needed while a plain card is available |

## 6. Build, test and verify

```sh
pio test -e native                 # unit tests on the host
pio run -e memento_app             # firmware
pio run -e memento_poc             # hardware bring-up firmware
pio run -e memento_app -t upload   # flash the firmware
pio device monitor -b 115200       # logs
node --check web/js/portal.js      # syntax of the page code, for each script
node --test web/test/*_test.js     # converter, time-zone and page-load tests
```

A `justfile` wraps these commands (`just` lists them, `just check` runs everything). PlatformIO is
used for the firmware only; the web and tool tests run through `just`. Run the `pio` commands one
after another: the environments share build metadata. A new source in
`src/` or in the native test build must be added to that environment's `build_src_filter` in
`platformio.ini`. Changes to `web/` need a firmware rebuild, because the files are embedded.
`build_info.py` gives `build_info.cpp` the `git describe` version, the build time and the machine
name, which the boot log and `/api/status` show; only that file recompiles for them. Releases are
tagged `vMAJOR.MINOR.PATCH` and listed in `CHANGELOG.md`, so a build on a tag reports `v1.0.0`, a build
three commits later `v1.0.0-3-g<hash>`, and `-dirty` marks uncommitted changes.

| Suite | What it covers |
|---|---|
| Native (Unity, in `test/test_native/`) | the `_logic` libraries, `mode_for_wake`, the error policy and the quiet-hours sleep |
| Node (`web/test/convert_test.js`) | placement, dithering, BMP encoding and the thumbnail helpers of `web/js/convert.js` |
| Node (`web/test/local_time_test.js`) | the POSIX rule `web/js/local_time.js` derives, for real zones from Node's zone database |
| Node (`web/test/load_test.js`) | the page's scripts load together in the order `portal.html` lists them: no duplicate names, none used too early |
| `tools/prepare_images.py` | the PC tool; `python -m unittest discover -p "*_test.py"` inside its virtual environment |

The device libraries, the hardware wrappers, the portal routes and the page behavior (the scripts
of `web/`) are not unit-tested: they need the board or a browser.

**Test-only build flags**, set per build and not meant for normal use:
`PLATFORMIO_BUILD_FLAGS=-DMEMENTO_CYCLE_TEST_INTERVAL_SECONDS=60` makes the timer wake every 60 s,
and `-DMEMENTO_WATCHDOG_TEST` hangs the cycle on purpose to test watchdog recovery. Flash the normal
build afterwards.

**On the board.** After a change to the firmware the maintainer runs checks on the board and judges
them by the serial log. They cover watchdog recovery, a broken photo file, state-slot recovery,
adding and removing photos with the progress kept, a held button at sleep, a full portal session
from a phone or laptop, thumbnails, and the problem messages (card removed, broken photo, portal
without a card). These checks are kept outside the repository.

## 7. Limits and known issues

**Limits**

- The panel has no partial refresh: every change takes about 30 s, and nothing else can use the
  panel meanwhile.
- The portal serves one request at a time. A client that stalls mid-upload ends in a watchdog reset
  (the frame then sleeps), and a laptop that keeps probing keeps the session open until the 30 min cap.
- Up to 1000 photos with ids of at most 16 characters. More than that needs an index file.
- The portal offers only 3, 6, 12 or 24 h; another saved interval is kept until the page changes it.
- Thumbnails load one at a time, so a long list takes a while to fill in. Photos uploaded before
  thumbnails or previews existed, or copied without them, show a placeholder or the thumbnail;
  there is no back-fill.
- Browsers keep thumbnails and previews for 30 days. A picture replaced under the same name (a tool
  re-run copied to the card, or an id deleted and reused) can show its old version in that browser
  for up to 30 days, unless the replacement has the same size as the old file, which is unlikely.
- The battery curve is a typical LiPo curve, not calibrated against this frame, and the sleep current
  has not been measured.
- A failed state save is only logged, so the user sees nothing: the photo is shown, but the progress
  is not kept and a later cycle may repeat it.
- The state and the photos live on a FAT-family filesystem without a journal, so a power loss during
  a write can still corrupt the card; the two state slots only limit the damage to the state.
  exFAT works, but its behavior on power loss is unmeasured.
- There is no HTTPS or login; the WPA2 password protects the portal.

**Unverified**

- Whether the problem record in RTC memory survives a watchdog reset.
- The `PortalNoWifi` message and the portal's temp-file and listing failures: they cannot be
  provoked on a working board.
- Waking on the button's release to avoid the 60 s wait at sleep (it needs wake-on-high with this
  button circuit).

**Harmless log lines**

- `netstack cb reg failed` when Wi-Fi is turned off at the end of a portal session: Wi-Fi turns off
  and the frame sleeps normally.
- The task watchdog's own panic line carries a timestamp that is off by about a tenth; the
  application's clock is right.
- `Bus already started in Master Mode` warnings from the display library at start.
