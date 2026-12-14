# Using Memento

<p align="center">
  <img src="images/frame-render.jpg" width="600" alt="Render of the Memento frame: a wooden bezel around the e-paper photo, with a blue light line below it">
</p>

Memento is a photo frame with an e-paper screen. It shows one of your photos, changes to another
one every few hours, and sleeps in between, so a charged battery lasts a long time. You add photos
from your phone through a web page that the frame makes itself. There is no app, no account and no
internet connection. Inside is a
[Soldered Inkplate 6COLOR](https://docs.soldered.com/inkplate/6color/overview/) board.

<p class="kicker"><strong>Contents</strong></p>

- [The first time](#the-first-time)
- [The buttons](#the-buttons)
- [Adding photos from your phone](#adding-photos-from-your-phone)
- [The light](#the-light)
- [Messages on the screen](#messages-on-the-screen)
- [Battery](#battery)
- [Updating the firmware](#updating-the-firmware)
- [Your own Wi-Fi name and password](#your-own-wi-fi-name-and-password)
- [If something goes wrong](#if-something-goes-wrong)
- [Photos from a computer](#photos-from-a-computer)

## The first time

1. Switch the frame on with the **I/O** button, and leave it on.
2. Press the **WAKE** button briefly. The light fades white: the frame is on.
3. If the battery is low, charge the frame with a USB cable first (see "Battery" below).
4. Add your photos from your phone (see "Adding photos from your phone" below).

## The buttons

The frame has two buttons:

- **WAKE** (left) is the button you use. In this guide, "the button" means this one.
- **I/O** (right) is the main switch. Leave it on. Switch it off only to store or ship the frame:
  off, it uses no battery, and the screen keeps its photo. Unplug the USB cable first: some
  Inkplate boards cannot switch fully off while it is plugged in, a known board issue.

While you hold the button, the light tells you when to let go:

| You do | The light | The frame does |
|---|---|---|
| Press it briefly | Fades white | Nothing else: it shows that the frame is on. |
| Hold it until the light turns green (about 1 second), then let go | White, then green | Shows the next photo. The screen takes about 30 seconds to change. |
| Hold it until the light turns blue (about 5 seconds), then let go | White, green, then blue | Starts its own Wi-Fi network and web page (below). The photo stays. |

If the light turns amber instead, the battery is low (see "Battery" below). Held until blue by
mistake? Press the button once to close the web page again.

The frame also changes the photo by itself, every 6 hours unless you choose otherwise. Every photo
comes once before any photo comes again. A short press to check the frame does not put off the
next photo.

## Adding photos from your phone

1. Hold the button until the light turns blue (about 5 seconds), then let go. The light breathes
   blue.
2. Turn off **mobile data** on your phone. Otherwise the browser may try to reach the frame over the
   internet and never find it.
3. Join the Wi-Fi network **Memento** with password **memoment**. Your own name and password can be
   set instead (see "Your own Wi-Fi name and password" below).
4. Open **http://memento.home.arpa** in your browser. If that address doesn't open, use
   **http://192.0.2.1**.

Your phone may show a Wi-Fi sign-in window first. That window cannot pick photos, so close it and
use your normal browser.

<p align="center">
  <img src="images/portal-photos.jpg" width="30%" alt="The Photos tab">
  <img src="images/portal-editor.jpg" width="30%" alt="Adding a photo">
  <img src="images/portal-frame.jpg" width="30%" alt="The Frame tab">
</p>

The frame holds up to 1000 photos. The page has three tabs at the bottom.

- **Photos** shows the photo on the frame now and all the photos on the frame. Tap a photo to give
  it a caption, to show it now, to show it next, or to delete it.
  - **Show now** changes the frame to that photo within about 30 seconds and closes the page.
  - **Show next** makes it the next photo the frame shows. After that the frame goes on with the
    others as usual.
- **Add** lets you pick a photo. The preview shows it exactly as the frame will, in the screen's
  seven colors. **Fit** shows the whole photo with borders, and **Fill** covers the whole screen.
  Pinch or use the slider to zoom, and drag to choose the part you want. Add a caption if you like,
  then tap **Add to the frame**. It takes a few seconds.
- **Frame** shows the battery and how many photos have been shown in this round. You can also
  change how often a new photo comes (every 3, 6, 12 or 24 hours) and set **quiet hours**. During
  quiet hours the frame changes no photo, and the first new photo of the day comes when they end.
  The button still works at night.

<p align="center">
  <img src="images/portal-photo-sheet.jpg" width="30%" alt="A photo with Show now and Show next">
  <img src="images/portal-sleep.jpg" width="30%" alt="Letting the frame sleep">
</p>

**When you are done**, tap the moon at the top right, then **Sleep now**. The frame also goes back
to sleep when you press its button, after 10 minutes without anything happening on the page, or
after 30 minutes in any case.

The frame's screen keeps its photo without power, so it does not matter that the frame sleeps.

## The light

| Light | Meaning |
|---|---|
| White | The frame is on: while you hold the button, after a short press, and once after a firmware update |
| Green | Let go now for the next photo. A green fade after you let go: a new photo is on its way |
| Blue | Let go now and the web page starts |
| Slow blue breathing | The web page is open |
| Steady blue | A firmware update is arriving |
| Red blinking | A message is being drawn on the screen instead of a photo (below), or a firmware update failed |
| One amber fade, instead of white, green or blue | The battery is too low: the screen says **Please charge**, and the frame waits to be charged (below) |

When the frame changes photos by itself, or when you switch it on, the light stays off.

## Messages on the screen

After a button press, the frame may show a message instead of a photo. When the frame changes
photos by itself it never shows these messages. It keeps the photo instead, and the web page tells
you about the problem the next time you open it.

| Message | What to do |
|---|---|
| No photos yet. | Add photos through the web page (the message tells you how). |
| SD card not readable. | Take the memory card out and put it back firmly, then hold the button until the light turns green. If it happens again, check the card on a computer. |
| A photo could not be shown. | Hold the button until the light turns green for another photo. If the same photo keeps failing, delete it in the web page. |
| The portal could not start. | The web page could not start, because the memory card could not be read when you held the button. Reseat the card, then hold the button until the light turns blue. |
| Wi-Fi could not start. | Hold the button until the light turns blue again. |

## Battery

The battery level is shown on the **Frame** tab. Charge the frame with a USB cable.

When the battery gets low (15%), the frame shows one more photo with **Please charge** in the
bottom-right corner. Then it stops changing photos, so it does not run flat. While it waits, the
light fades amber when you press the button, and nothing else happens: no new photo and no web
page. Plug in the USB cable: once the battery is back at 30%, the button works as usual again.

## Updating the firmware

The firmware is the frame's own software. New versions are published on the project's
[releases page](https://github.com/stdstijn/memento/releases), each with a short list of what
changed. You don't have to update: a frame keeps working on the version it has.

1. Download `firmware.bin` from the release onto your phone first, while it still has internet:
   the frame's Wi-Fi has none.
2. Open the web page in your normal browser (not the Wi-Fi sign-in window).
3. On the **Frame** tab, under **Help**, open **Firmware update**, tap **Choose file** and pick
   `firmware.bin`, then tap **Install**.
4. When it is done, the frame restarts and its light fades white once. The new firmware is
   running. The photo stays.

A red blink means the update was not installed, and the old firmware still runs. If a new firmware
fails at its first start, the frame goes back to the old one by itself, and the web page says so.
An update keeps your photos and captions. Your settings stay too, unless the release notes say
that this version resets them.

You can see the version that runs on the **Frame** tab, under **Help → Details**.

## Your own Wi-Fi name and password

Put the memory card in a computer and create a file `memento/wifi.txt` with two lines: the network
name, then the password (at least 8 characters).

```
YourFrame
very-good-password
```

Delete the file to go back to **Memento** / **memoment**.

## If something goes wrong

- **The light stays off when you press the button.** Check that **I/O** is on. If it is, unplug
  the USB cable, switch I/O off, wait 10 seconds, switch it on again and press the button.
  Otherwise the battery may be empty: charge it for a while, then press the button.
- **The photos come in a strange order, or the frame forgets its settings.** Deleting
  `memento/state_a.bin` and `memento/state_b.bin` from the memory card starts the frame afresh. Your
  photos and captions stay. The interval and quiet hours go back to their defaults, so set them
  again in the web page.
- **The web page won't start at all, even with a good card and a charged battery.** The frame can
  always be repaired over USB with a computer: see the [project page](https://github.com/stdstijn/memento).

## Photos from a computer

Photos can also be prepared on a computer and copied to the memory card. See
[`tools/`](https://github.com/stdstijn/memento/tree/main/tools) in the project.
