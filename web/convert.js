// Photo conversion without the DOM, so Node can test it (web/test/convert_test.js).

const PANEL_WIDTH = 600;
const PANEL_HEIGHT = 448;
const CHANNELS_RGBA = 4;
const CHANNELS_RGB = 3;
const CHANNEL_MAX = 255;

// The exact values the BMP must contain: the device rejects any other pixel (photo_palette in
// display_bmp.cpp).
const DEVICE_PALETTE = [
    [0, 0, 0],
    [255, 255, 255],
    [0, 255, 0],
    [0, 0, 255],
    [255, 0, 0],
    [255, 255, 0],
    [255, 128, 0],
];

// The colors the dither matches against and the preview shows, in DEVICE_PALETTE order. A
// separate table so that measured panel colors can replace these without changing the output.
const MATCH_PALETTE = [
    [0, 0, 0],
    [255, 255, 255],
    [0, 255, 0],
    [0, 0, 255],
    [255, 0, 0],
    [255, 255, 0],
    [255, 128, 0],
];

// Floyd-Steinberg weights, in sixteenths.
const ERROR_AHEAD = 7 / 16;
const ERROR_BELOW_BEHIND = 3 / 16;
const ERROR_BELOW = 5 / 16;
const ERROR_BELOW_AHEAD = 1 / 16;

// The largest centered rectangle with the source's aspect ratio that fits the panel. Whole
// pixels, because a fractional edge blends the photo with the bars into a dithered fringe.
// Rounding never exceeds the panel, since the exact size is at most the panel size.
function fitRectangle(sourceWidth, sourceHeight) {
    const scale = Math.min(PANEL_WIDTH / sourceWidth, PANEL_HEIGHT / sourceHeight);
    const width = Math.round(sourceWidth * scale);
    const height = Math.round(sourceHeight * scale);

    return {
        x: Math.round((PANEL_WIDTH - width) / 2),
        y: Math.round((PANEL_HEIGHT - height) / 2),
        width,
        height,
    };
}

function clampChannel(value) {
    return Math.min(CHANNEL_MAX, Math.max(0, value));
}

function nearestPaletteIndex(red, green, blue) {
    let bestIndex = 0;
    let bestDistance = Infinity;

    for (let index = 0; index < MATCH_PALETTE.length; ++index) {
        const color = MATCH_PALETTE[index];
        const distance =
            (red - color[0]) ** 2 +
            (green - color[1]) ** 2 +
            (blue - color[2]) ** 2;

        if (distance < bestDistance) {
            bestDistance = distance;
            bestIndex = index;
        }
    }

    return bestIndex;
}

function spreadError(work, width, height, x, y, error, weight) {
    if (x < 0 || x >= width || y >= height) {
        return;
    }

    const offset = (y * width + x) * CHANNELS_RGB;
    for (let channel = 0; channel < CHANNELS_RGB; ++channel) {
        work[offset + channel] += error[channel] * weight;
    }
}

// Serpentine scan: alternate rows run right to left, which avoids diagonal streaks.
// Reads `rgba` (ImageData layout, alpha ignored) and returns one palette index per pixel.
function ditherToIndices(rgba, width, height) {
    const indices = new Uint8Array(width * height);
    const work = new Float32Array(width * height * CHANNELS_RGB);

    for (let pixel = 0; pixel < width * height; ++pixel) {
        for (let channel = 0; channel < CHANNELS_RGB; ++channel) {
            work[pixel * CHANNELS_RGB + channel] = rgba[pixel * CHANNELS_RGBA + channel];
        }
    }

    const error = [0, 0, 0];
    for (let y = 0; y < height; ++y) {
        let step = 1;
        let x = 0;
        if (y % 2 === 1) {
            step = -1;
            x = width - 1;
        }

        for (let count = 0; count < width; ++count, x += step) {
            const pixel = y * width + x;
            const red = clampChannel(work[pixel * CHANNELS_RGB]);
            const green = clampChannel(work[pixel * CHANNELS_RGB + 1]);
            const blue = clampChannel(work[pixel * CHANNELS_RGB + 2]);

            const index = nearestPaletteIndex(red, green, blue);
            const color = MATCH_PALETTE[index];
            indices[pixel] = index;

            error[0] = red - color[0];
            error[1] = green - color[1];
            error[2] = blue - color[2];

            spreadError(work, width, height, x + step, y, error, ERROR_AHEAD);
            spreadError(work, width, height, x - step, y + 1, error, ERROR_BELOW_BEHIND);
            spreadError(work, width, height, x, y + 1, error, ERROR_BELOW);
            spreadError(work, width, height, x + step, y + 1, error, ERROR_BELOW_AHEAD);
        }
    }

    return indices;
}

// Writes the colors of `palette` for `indices` into `rgba` (ImageData layout), fully opaque.
function paintIndices(indices, palette, rgba) {
    for (let pixel = 0; pixel < indices.length; ++pixel) {
        const color = palette[indices[pixel]];
        const offset = pixel * CHANNELS_RGBA;

        rgba[offset] = color[0];
        rgba[offset + 1] = color[1];
        rgba[offset + 2] = color[2];
        rgba[offset + 3] = CHANNEL_MAX;
    }
}

// Browsers load this as a plain script; Node's tests load it as a module.
if (typeof module !== 'undefined') {
    module.exports = {
        PANEL_WIDTH,
        PANEL_HEIGHT,
        DEVICE_PALETTE,
        MATCH_PALETTE,
        fitRectangle,
        nearestPaletteIndex,
        ditherToIndices,
        paintIndices,
    };
}
