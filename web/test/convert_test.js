// Run with: node --test web/test/
const test = require('node:test');
const assert = require('node:assert');

const {
    PANEL_WIDTH,
    PANEL_HEIGHT,
    DEVICE_PALETTE,
    MATCH_PALETTE,
    fitRectangle,
    nearestPaletteIndex,
    ditherToIndices,
    paintIndices,
} = require('../convert.js');

const BLACK = 0;
const ORANGE = 6;

function solidImage(width, height, color) {
    const rgba = new Uint8ClampedArray(width * height * 4);
    for (let pixel = 0; pixel < width * height; ++pixel) {
        rgba.set([color[0], color[1], color[2], 255], pixel * 4);
    }

    return rgba;
}

test('a portrait photo fits with white bars left and right', () => {
    const expected = { x: 132, y: 0, width: 336, height: PANEL_HEIGHT };

    assert.deepStrictEqual(fitRectangle(3000, 4000), expected);
});

test('a photo with the panel aspect ratio fills the panel', () => {
    const expected = { x: 0, y: 0, width: PANEL_WIDTH, height: PANEL_HEIGHT };

    assert.deepStrictEqual(fitRectangle(1200, 896), expected);
});

test('a 4:3 photo fits on whole pixels', () => {
    const expected = { x: 2, y: 0, width: 597, height: PANEL_HEIGHT };

    assert.deepStrictEqual(fitRectangle(4000, 3000), expected);
});

test('both palettes list the same number of colors', () => {
    assert.strictEqual(MATCH_PALETTE.length, DEVICE_PALETTE.length);
});

test('each match color is its own nearest color', () => {
    MATCH_PALETTE.forEach((color, index) => {
        assert.strictEqual(nearestPaletteIndex(color[0], color[1], color[2]), index);
    });
});

test('a near-orange color maps to orange', () => {
    assert.strictEqual(nearestPaletteIndex(240, 120, 10), ORANGE);
});

test('an image of one match color dithers to that index only', () => {
    MATCH_PALETTE.forEach((color, index) => {
        const indices = ditherToIndices(solidImage(8, 4, color), 8, 4);

        assert.ok(indices.every((value) => value === index), 'color ' + index);
    });
});

test('a gradient dithers to valid palette indices', () => {
    const width = 64;
    const height = 16;

    const rgba = new Uint8ClampedArray(width * height * 4);
    for (let pixel = 0; pixel < width * height; ++pixel) {
        const x = pixel % width;
        rgba.set([x * 4, 200 - x * 3, (x * 7) % 256, 0], pixel * 4);
    }

    const indices = ditherToIndices(rgba, width, height);

    assert.strictEqual(indices.length, width * height);
    assert.ok(indices.every((value) => value < DEVICE_PALETTE.length));
});

test('painting writes the given palette, fully opaque', () => {
    const rgba = new Uint8ClampedArray(2 * 4);

    paintIndices(Uint8Array.of(ORANGE, BLACK), DEVICE_PALETTE, rgba);

    assert.deepStrictEqual(Array.from(rgba), [255, 128, 0, 255, 0, 0, 0, 255]);
});

// Mid grey has colored pixels with this palette (orange is its nearest color); the error
// diffusion must still keep the average color neutral.
test('mid grey keeps its average color per channel', () => {
    const width = 32;
    const height = 32;

    const indices = ditherToIndices(solidImage(width, height, [128, 128, 128]), width, height);
    const rgba = new Uint8ClampedArray(width * height * 4);
    paintIndices(indices, MATCH_PALETTE, rgba);

    for (let channel = 0; channel < 3; ++channel) {
        let sum = 0;
        for (let offset = channel; offset < rgba.length; offset += 4) {
            sum += rgba[offset];
        }

        const average = sum / (width * height);
        assert.ok(Math.abs(average - 128) < 8, 'channel ' + channel + ' average ' + average);
    }
});
