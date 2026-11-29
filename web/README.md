# web

The portal's browser code: the page the frame serves on its own Wi-Fi network, where photos are
added, captions edited and settings changed. The page converts photos itself (EXIF rotation,
Fit/Fill placement, Floyd-Steinberg dithering to the panel's seven colors, the display BMP), so
the device only validates and stores them.

## Files

| File | Role |
|---|---|
| `portal.html`, `portal.css` | the page and its style |
| `portal.js` | photo list, photo sheet, captions, status, settings and uploads |
| `editor.js` | the photo editor: fit, fill, zoom, drag, download and upload |
| `convert.js` | photo conversion without the DOM, so Node can test it |
| `convert_test.js` | tests of `convert.js` |
| `local_time.js` | the phone's time zone as a POSIX rule for the frame's quiet hours |
| `local_time_test.js` | tests of `local_time.js` |

The files are plain scripts, no bundler and no dependencies. They share globals: the page loads
`convert.js`, `portal.js`, `editor.js` and `local_time.js` in that order, and a file may use
another file's functions and elements only when it calls them, never while it loads. `convert.js`
and `local_time.js` also export their functions for Node when loaded as a module.

## Use

`board_build.embed_files` in `platformio.ini` embeds every file but the tests in the firmware, so
a page change needs a firmware build and flash. The page talks to the device only through its
HTTP routes (`/api/...`). A new file must be added to `embed_files` and served by the portal.

## Development

```sh
node --check portal.js        # syntax only; behavior needs a browser
node --check editor.js
node --test convert_test.js   # converter tests
node --test local_time_test.js # time-zone rule tests
```

`just test-web` runs them from the repository root. The page itself is not tested without a
browser: after a change, open it on the frame or a phone.
