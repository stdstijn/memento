# web

The portal's browser code: the page the frame serves on its own Wi-Fi network, where photos are
added, captions edited and settings changed. The page converts photos itself (EXIF rotation,
Fit/Fill placement, Floyd-Steinberg dithering to the panel's seven colors, the display BMP), so
the device only validates and stores them.

## Files

| File | Role |
|---|---|
| `portal.html` | the page; it links the stylesheets and scripts in the order they apply |
| `inline_assets.py` | build step: writes `portal.bundle.html`, the page with its stylesheets and scripts inline (git-ignored) |
| `css/base.css` | colours, the reset, views, labels, soft text and the buttons |
| `css/shell.css` | the header, the sheets' shared frame, the toast and the tab bar |
| `css/gallery.css`, `css/photo_sheet.css`, `css/editor.css`, `css/upload.css`, `css/frame.css`, `css/sleep.css` | the style of the script with the same name |
| `js/portal.js` | shared parts: the toast, sending a setting, the tabs, loading the page and its start |
| `js/captions.js` | cleaning, counting, loading and saving captions |
| `js/frame.js` | the Frame tab: status tiles, Details, the clock, the interval, the quiet hours and the firmware update |
| `js/gallery.js` | the Photos tab: the photo on the frame, the collection, and picture loading |
| `js/photo_sheet.js` | the photo sheet: caption, Show now, Show next and Delete |
| `js/upload.js` | sending a photo with its thumbnail and preview, and the progress rows |
| `js/sleep.js` | the sleep sheet and the exit screen |
| `js/editor.js` | the photo editor: fit, fill, zoom, drag, save a copy and upload |
| `js/convert.js` | photo conversion without the DOM, so Node can test it |
| `js/local_time.js` | the phone's time zone as a POSIX rule for the frame's quiet hours |
| `test/convert_test.js` | tests of `convert.js` |
| `test/local_time_test.js` | tests of `local_time.js` |
| `test/load_test.js` | loads all scripts in the page's order against a stand-in document, and checks that the page links every stylesheet and script |

`css/` and `js/` hold exactly what the browser gets; `test/` runs in Node only and is never embedded.
The stylesheets keep their order: when two rules match an element equally, the later file wins.

The scripts are plain scripts without dependencies; the only build step is `inline_assets.py`. They share globals: the page loads
the scripts in the order `portal.html` lists them (`convert.js` and `local_time.js` first, `editor.js`
last), and a file may use another file's functions and elements only when it calls them, never
while it loads; `portal.js` starts the page once every script has loaded. Each file declares the
elements it works with and wires their listeners at its end. Top-level names must be unique
across all the files: a name declared twice stops the later file from loading at all
("Identifier '…' has already been declared"), which `node --check` cannot see, so
`load_test.js` loads them together.
`convert.js` and `local_time.js` also export their functions for Node when loaded as a module.

Failures reach the person as a toast or in the row or line they concern. `console.warn` is used
only where a caught error would otherwise leave no trace, for debugging with a connected phone.

## Use

Before every firmware build, `inline_assets.py` (a PlatformIO `pre:` script) copies `portal.html`
to `portal.bundle.html` with its stylesheet links replaced by one inline `<style>` and its
`<script src>` tags by one inline `<script>`, each holding the files in the same order. The
firmware embeds only that page, so opening it takes one request: the device serves one request at
a time and closes the connection after each reply, so every separate file would add a connection. A page change needs a firmware build and flash. The
page talks to the device only through its HTTP routes (`/api/...`). A new stylesheet goes in `css/`
and a new script in `js/`; each needs only its tag in `portal.html` (`load_test.js` fails without
it). A file may not contain `</style` or `</script`, which would end the inline block early (the
build stops on it).

## Development

```sh
node --check js/portal.js     # syntax only, for each script; behavior needs a browser
node --test test/*_test.js    # converter, time-zone rule and page-load tests
```

`just test-web` runs them from the repository root. Behavior is not tested without a browser:
after a change, open it on the frame or a phone.
