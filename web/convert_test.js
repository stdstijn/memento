// Run with: node --test web/convert_test.js
const test = require('node:test');
const assert = require('node:assert');
const zlib = require('node:zlib');

const {
    PANEL_WIDTH,
    PANEL_HEIGHT,
    DEVICE_PALETTE,
    MATCH_PALETTE,
    BMP_FILE_SIZE,
    MAXIMUM_ZOOM,
    coverScale,
    minimumZoom,
    placePhoto,
    panCenter,
    nearestPaletteIndex,
    ditherToIndices,
    paintIndices,
    encodeDisplayBmp,
    photoId,
    THUMBNAIL_WIDTH,
    THUMBNAIL_HEIGHT,
    THUMBNAIL_MAX_BYTES,
    photoIdFromFileName,
    averageHalf,
    thumbnailFitsDevice,
    PREVIEW_MAX_BYTES,
    previewFitsDevice,
    devicePaletteIndices,
    crc32,
    encodePalettePng,
} = require('./convert.js');

const BLACK = 0;
const ORANGE = 6;

function solidImage(width, height, color) {
    const rgba = new Uint8ClampedArray(width * height * 4);
    for (let pixel = 0; pixel < width * height; ++pixel) {
        rgba.set([color[0], color[1], color[2], 255], pixel * 4);
    }

    return rgba;
}

function fitted(width, height) {
    return placePhoto(width, height, minimumZoom(width, height), width / 2, height / 2);
}

test('a portrait photo fits with white bars left and right', () => {
    const expected = { x: 132, y: 0, width: 336, height: PANEL_HEIGHT };

    assert.deepStrictEqual(fitted(3000, 4000), expected);
});

test('a photo with the panel aspect ratio fills the panel', () => {
    const expected = { x: 0, y: 0, width: PANEL_WIDTH, height: PANEL_HEIGHT };

    assert.deepStrictEqual(fitted(1200, 896), expected);
});

test('a 4:3 photo fits on whole pixels', () => {
    const expected = { x: 2, y: 0, width: 597, height: PANEL_HEIGHT };

    assert.deepStrictEqual(fitted(4000, 3000), expected);
});

test('a 16:10 photo fits with bars above and below', () => {
    const expected = { x: 0, y: 37, width: PANEL_WIDTH, height: 375 };

    assert.deepStrictEqual(fitted(1600, 1000), expected);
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

test('the BMP header is the one the device accepts', () => {
    const bytes = encodeDisplayBmp(new Uint8Array(PANEL_WIDTH * PANEL_HEIGHT));
    const view = new DataView(bytes.buffer);

    assert.strictEqual(bytes.length, 806454);
    assert.strictEqual(BMP_FILE_SIZE, 806454);
    assert.strictEqual(String.fromCharCode(bytes[0], bytes[1]), 'BM');
    assert.strictEqual(view.getUint32(2, true), 806454);
    assert.strictEqual(view.getUint32(6, true), 0);
    assert.strictEqual(view.getUint32(10, true), 54);
    assert.strictEqual(view.getUint32(14, true), 40);
    assert.strictEqual(view.getInt32(18, true), 600);
    assert.strictEqual(view.getInt32(22, true), 448);
    assert.strictEqual(view.getUint16(26, true), 1);
    assert.strictEqual(view.getUint16(28, true), 24);
    assert.strictEqual(view.getUint32(30, true), 0);
    assert.strictEqual(view.getUint32(34, true), 806400);
    assert.strictEqual(view.getUint32(46, true), 0);
    assert.strictEqual(view.getUint32(50, true), 0);
});

test('the BMP stores the top row last, in blue-green-red order', () => {
    const indices = new Uint8Array(PANEL_WIDTH * PANEL_HEIGHT);
    indices[0] = ORANGE;

    const bytes = encodeDisplayBmp(indices);
    const topRowOffset = 54 + (PANEL_HEIGHT - 1) * PANEL_WIDTH * 3;

    const topRowStart = Array.from(bytes.subarray(topRowOffset, topRowOffset + 6));

    assert.deepStrictEqual(topRowStart, [0, 128, 255, 0, 0, 0]);
    assert.deepStrictEqual(Array.from(bytes.subarray(54, 57)), [0, 0, 0]);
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

test('a photo id is a valid device id', () => {
    assert.match(photoId(Date.UTC(2026, 10, 23)), /^[a-z0-9]{1,32}$/);
});

// The device lists ids in sorted order; equal-length ids sort like their times.
test('photo ids sort by time until 2059', () => {
    const earlier = photoId(Date.UTC(2026, 0, 1));
    const later = photoId(Date.UTC(2059, 0, 1));

    assert.strictEqual(earlier.length, 8);
    assert.strictEqual(later.length, 8);
    assert.ok(earlier < later);
});

test('at zoom 1 a photo covers the panel exactly, centered', () => {
    const area = placePhoto(3000, 4000, 1, 1500, 2000);

    assert.deepStrictEqual(area, { x: 0, y: -176, width: PANEL_WIDTH, height: 800 });
});

test('between the minimum zoom and 1 the bars shrink', () => {
    const area = placePhoto(3000, 4000, 0.8, 1500, 2000);

    assert.strictEqual(area.height, 640);
    assert.strictEqual(area.width, 480);
    assert.strictEqual(area.x, 60);
    assert.strictEqual(area.y, -96);
});

test('zooming in scales the photo by the zoom factor', () => {
    const whole = placePhoto(4000, 3000, 1, 2000, 1500);
    const zoomed = placePhoto(4000, 3000, 2, 2000, 1500);

    assert.ok(Math.abs(zoomed.width - whole.width * 2) <= 1);
    assert.ok(Math.abs(zoomed.height - whole.height * 2) <= 1);
});

test('a zoomed photo centered near a corner leaves no gap', () => {
    const area = placePhoto(4000, 3000, MAXIMUM_ZOOM, 0, 3000);

    assert.strictEqual(area.x, 0);
    assert.strictEqual(area.y + area.height, PANEL_HEIGHT);
});

test('at the deepest zoom each panel pixel still has a photo pixel', () => {
    const scale = Math.min(1, coverScale(4592, 8160) * MAXIMUM_ZOOM);
    const copyWidth = Math.round(4592 * scale);

    assert.ok(coverScale(copyWidth, Math.round(8160 * scale)) * MAXIMUM_ZOOM <= 1.001);
});

test('dragging right moves the view to the left part of the photo', () => {
    const center = panCenter(4000, 3000, 2, 2000, 1500, 100, 0);
    const scale = coverScale(4000, 3000) * 2;

    assert.ok(Math.abs(center.x - (2000 - 100 / scale)) < 1e-9);
    assert.strictEqual(center.y, 1500);
});

test('dragging past an edge stops at the edge and builds up no distance', () => {
    const atEdge = panCenter(4000, 3000, 2, 2000, 1500, 10000, 0);
    const back = panCenter(4000, 3000, 2, atEdge.x, atEdge.y, -10, 0);

    assert.strictEqual(placePhoto(4000, 3000, 2, atEdge.x, atEdge.y).x, 0);
    assert.ok(placePhoto(4000, 3000, 2, back.x, back.y).x < 0);
});

test('a photo smaller than the panel on an axis stays centered on it', () => {
    const center = panCenter(3000, 4000, 0.8, 1500, 2000, 50, 0);

    assert.strictEqual(center.x, 1500);
});

test('a thumbnail is a whole-pixel half of the panel with the same shape', () => {
    assert.strictEqual(THUMBNAIL_WIDTH * 2, PANEL_WIDTH);
    assert.strictEqual(THUMBNAIL_HEIGHT * 2, PANEL_HEIGHT);
    assert.ok(Number.isInteger(THUMBNAIL_WIDTH));
    assert.ok(Number.isInteger(THUMBNAIL_HEIGHT));
    assert.strictEqual(THUMBNAIL_WIDTH * PANEL_HEIGHT, THUMBNAIL_HEIGHT * PANEL_WIDTH);
});

test('photo ids come from file names the device accepts', () => {
    assert.strictEqual(photoIdFromFileName('mhx3k2a1.bmp'), 'mhx3k2a1');
    assert.strictEqual(photoIdFromFileName('a'.repeat(16) + '.bmp'), 'a'.repeat(16));

    assert.strictEqual(photoIdFromFileName('a'.repeat(17) + '.bmp'), null);
    assert.strictEqual(photoIdFromFileName('Holiday.bmp'), null);
    assert.strictEqual(photoIdFromFileName('holiday.BMP'), null);
    assert.strictEqual(photoIdFromFileName('holiday.jpg'), null);
    assert.strictEqual(photoIdFromFileName('my photo.bmp'), null);
    assert.strictEqual(photoIdFromFileName('.bmp'), null);
});

test('halving keeps a flat colour and makes the image opaque', () => {
    const rgba = solidImage(4, 2, [255, 128, 0]);
    rgba[3] = 0;
    const half = averageHalf(rgba, 4, 2);

    assert.strictEqual(half.length, 2 * 1 * 4);
    assert.deepStrictEqual(Array.from(half), [255, 128, 0, 255, 255, 128, 0, 255]);
});

test('halving averages each 2 x 2 block, so a dither becomes its mixed colour', () => {
    // Left block: a black and white checker. Right block: three blue pixels and one red.
    const rgba = new Uint8ClampedArray([
        0, 0, 0, 255, 255, 255, 255, 255, 0, 0, 255, 255, 255, 0, 0, 255,
        255, 255, 255, 255, 0, 0, 0, 255, 0, 0, 255, 255, 0, 0, 255, 255,
    ]);
    const half = averageHalf(rgba, 4, 2);

    assert.deepStrictEqual(Array.from(half), [128, 128, 128, 255, 64, 0, 191, 255]);
});

test('only thumbnails within the device limit are sent', () => {
    assert.ok(thumbnailFitsDevice(5000));
    assert.ok(thumbnailFitsDevice(THUMBNAIL_MAX_BYTES));

    assert.ok(!thumbnailFitsDevice(THUMBNAIL_MAX_BYTES + 1));
    assert.ok(!thumbnailFitsDevice(0));
});

test('only previews within the device limit are sent', () => {
    assert.ok(previewFitsDevice(60000));
    assert.ok(previewFitsDevice(PREVIEW_MAX_BYTES));

    assert.ok(!previewFitsDevice(PREVIEW_MAX_BYTES + 1));
    assert.ok(!previewFitsDevice(0));
});

// The chunks of a PNG as { type, data }, after checking the signature and every CRC with zlib's.
function readPngChunks(bytes) {
    const buffer = Buffer.from(bytes);
    const signature = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a];
    assert.deepStrictEqual([...buffer.subarray(0, 8)], signature);

    const chunks = [];
    let offset = 8;
    while (offset < buffer.length) {
        const length = buffer.readUInt32BE(offset);
        const typeAndData = buffer.subarray(offset + 4, offset + 8 + length);
        assert.strictEqual(buffer.readUInt32BE(offset + 8 + length), zlib.crc32(typeAndData));
        const type = typeAndData.subarray(0, 4).toString('latin1');
        chunks.push({ type, data: typeAndData.subarray(4) });
        offset += 12 + length;
    }

    return chunks;
}

test('crc32 gives the standard check value', () => {
    assert.strictEqual(crc32(Buffer.from('123456789')), 0xcbf43926);
    assert.strictEqual(crc32(new Uint8Array(0)), 0);
});

test('a palette PNG holds the palette and decodes back to the same indices', async () => {
    const width = 5;
    const height = 3;
    const indices = new Uint8Array([0, 1, 2, 3, 4, 5, 6, 0, 1, 2, 3, 4, 5, 6, 0]);
    const png = await encodePalettePng(indices, width, height, MATCH_PALETTE);
    const chunks = readPngChunks(png);

    assert.deepStrictEqual(chunks.map((chunk) => chunk.type), ['IHDR', 'PLTE', 'IDAT', 'IEND']);

    const header = chunks[0].data;
    assert.strictEqual(header.readUInt32BE(0), width);
    assert.strictEqual(header.readUInt32BE(4), height);
    assert.deepStrictEqual([...header.subarray(8)], [8, 3, 0, 0, 0]);

    assert.deepStrictEqual([...chunks[1].data], MATCH_PALETTE.flat());

    const rows = zlib.inflateSync(chunks[2].data);
    assert.strictEqual(rows.length, height * (width + 1));
    for (let y = 0; y < height; ++y) {
        assert.strictEqual(rows[y * (width + 1)], 0);
        assert.deepStrictEqual(
            [...rows.subarray(y * (width + 1) + 1, (y + 1) * (width + 1))],
            [...indices.subarray(y * width, (y + 1) * width)],
        );
    }

    assert.strictEqual(chunks[3].data.length, 0);
});

// A smooth gradient through mixed colours, which the dither turns into the noise of a photo.
function gradientImage(width, height) {
    const rgba = new Uint8ClampedArray(width * height * 4);
    for (let y = 0; y < height; ++y) {
        for (let x = 0; x < width; ++x) {
            const red = (255 * x) / width;
            const green = (255 * y) / height;
            rgba.set([red, green, 255 - (red + green) / 2, 255], (y * width + x) * 4);
        }
    }

    return rgba;
}

test('a panel-sized dithered preview stays within the device limit', async () => {
    const gradient = gradientImage(PANEL_WIDTH, PANEL_HEIGHT);
    const indices = ditherToIndices(gradient, PANEL_WIDTH, PANEL_HEIGHT);
    const png = await encodePalettePng(indices, PANEL_WIDTH, PANEL_HEIGHT, MATCH_PALETTE);

    assert.ok(previewFitsDevice(png.length), png.length + ' bytes');
});

test('decoded display BMP pixels map back to the device palette', () => {
    const rgba = new Uint8ClampedArray(DEVICE_PALETTE.length * 4);
    DEVICE_PALETTE.forEach((color, index) => rgba.set([...color, 255], index * 4));

    assert.deepStrictEqual([...devicePaletteIndices(rgba)], [0, 1, 2, 3, 4, 5, 6]);

    // A value shifted slightly by the browser still finds its colour.
    const shifted = new Uint8ClampedArray([250, 130, 3, 255]);
    assert.deepStrictEqual([...devicePaletteIndices(shifted)], [ORANGE]);
});
