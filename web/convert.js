// Photo conversion without the DOM, so Node can test it (web/convert_test.js).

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

// The display BMP the device accepts (is_valid_display_bmp_header in display_bmp.cpp): 24-bit,
// uncompressed, bottom-up rows of B, G, R. 600 pixels of 3 bytes need no row padding.
const BMP_FILE_HEADER_SIZE = 14;
const BMP_INFO_HEADER_SIZE = 40;
const BMP_HEADER_SIZE = BMP_FILE_HEADER_SIZE + BMP_INFO_HEADER_SIZE;
const BMP_ROW_SIZE = PANEL_WIDTH * CHANNELS_RGB;
const BMP_PIXEL_DATA_SIZE = BMP_ROW_SIZE * PANEL_HEIGHT;
const BMP_FILE_SIZE = BMP_HEADER_SIZE + BMP_PIXEL_DATA_SIZE;
const BMP_PLANES = 1;
const BMP_BITS_PER_PIXEL = 24;
// Byte offsets of the header fields written by writeBmpHeader.
const BMP_FILE_SIZE_OFFSET = 2;
const BMP_PIXEL_DATA_OFFSET = 10;
const BMP_INFO_HEADER_SIZE_OFFSET = 14;
const BMP_WIDTH_OFFSET = 18;
const BMP_HEIGHT_OFFSET = 22;
const BMP_PLANES_OFFSET = 26;
const BMP_BITS_PER_PIXEL_OFFSET = 28;
const BMP_PIXEL_DATA_SIZE_OFFSET = 34;

const ID_RADIX = 36;

// Zoom goes up to this factor; zoom 1 covers the panel exactly, smaller zooms add bars.
const MAXIMUM_ZOOM = 4;

// Half the panel on each axis (averageHalf), so the thumbnail keeps the panel's shape and stays
// sharp at twice the size on a phone.
const THUMBNAIL_WIDTH = PANEL_WIDTH / 2;
const THUMBNAIL_HEIGHT = PANEL_HEIGHT / 2;
const THUMBNAIL_TYPE = 'image/jpeg';
const THUMBNAIL_QUALITY = 0.75;
// The device rejects larger thumbnails (max_thumbnail_size in thumbnail.hpp).
const THUMBNAIL_MAX_BYTES = 32 * 1024;
// The preview is the dithered photo pixel for pixel as a palette PNG (encodePalettePng): exact,
// and about a fifth of the browser's own full-colour PNG.
const PREVIEW_TYPE = 'image/png';
// The device rejects larger previews (max_preview_size in thumbnail.hpp).
const PREVIEW_MAX_BYTES = 128 * 1024;

// Palette PNG (encodePalettePng): 8-bit indices, colour type 3, no interlace, and filter type 0
// (none) on every row, which compresses dithered rows about as well as the others.
const PNG_SIGNATURE = [0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a];
const PNG_BIT_DEPTH = 8;
const PNG_COLOR_TYPE_PALETTE = 3;
const PNG_IHDR_SIZE = 13;
// A chunk is its data length, its type, the data and a CRC, each field but the data 4 bytes.
const PNG_FIELD_SIZE = 4;
const PNG_DATA_OFFSET = 2 * PNG_FIELD_SIZE;
const PNG_CHUNK_OVERHEAD = 3 * PNG_FIELD_SIZE;
const PNG_FILTER_NONE = 0;
// CRC-32 as PNG (and zlib) define it: reflected polynomial, all bits set before and after.
const CRC32_POLYNOMIAL = 0xedb88320;
const CRC32_ALL_BITS = 0xffffffff;
const BYTE_VALUES = 256;
const BITS_PER_BYTE = 8;
const LOW_BYTE = 0xff;

// The device's rule for photo names (is_valid_image_id in image_entry.cpp).
const PHOTO_FILE_NAME = /^([a-z0-9]{1,16})\.bmp$/;

// The scale at which the photo just covers the whole panel.
function coverScale(sourceWidth, sourceHeight) {
    return Math.max(PANEL_WIDTH / sourceWidth, PANEL_HEIGHT / sourceHeight);
}

function clamp(value, minimum, maximum) {
    return Math.min(maximum, Math.max(minimum, value));
}

// The smallest zoom: the whole photo is visible, with bars where its shape differs.
function minimumZoom(sourceWidth, sourceHeight) {
    const fitScale = Math.min(PANEL_WIDTH / sourceWidth, PANEL_HEIGHT / sourceHeight);

    return fitScale / coverScale(sourceWidth, sourceHeight);
}

// Where the scaled photo starts on one panel axis. Smaller than the panel: centered, with bars.
// Larger: centered on `center` but never leaving a gap at an edge.
function placeOnAxis(panelSize, scaledSize, center) {
    if (scaledSize <= panelSize) {
        return (panelSize - scaledSize) / 2;
    }

    return clamp(panelSize / 2 - center, panelSize - scaledSize, 0);
}

// Where the whole photo is drawn on the panel, at `zoom` times the cover scale and around the
// photo point (centerX, centerY). Whole pixels, because a fractional edge blends the photo with
// the bars into a dithered fringe.
function placePhoto(sourceWidth, sourceHeight, zoom, centerX, centerY) {
    const scale = coverScale(sourceWidth, sourceHeight) * zoom;
    const width = Math.round(sourceWidth * scale);
    const height = Math.round(sourceHeight * scale);

    return {
        x: Math.round(placeOnAxis(PANEL_WIDTH, width, centerX * scale)),
        y: Math.round(placeOnAxis(PANEL_HEIGHT, height, centerY * scale)),
        width,
        height,
    };
}

// The photo center on one axis after it is moved, kept where placeOnAxis would put it, so that
// dragging past an edge does not build up distance that must be dragged back first.
function centerOnAxis(panelSize, sourceSize, scale, center) {
    const start = placeOnAxis(panelSize, sourceSize * scale, center * scale);

    return (panelSize / 2 - start) / scale;
}

// The photo center after dragging the preview by (deltaX, deltaY) panel pixels.
function panCenter(sourceWidth, sourceHeight, zoom, centerX, centerY, deltaX, deltaY) {
    const scale = coverScale(sourceWidth, sourceHeight) * zoom;

    return {
        x: centerOnAxis(PANEL_WIDTH, sourceWidth, scale, centerX - deltaX / scale),
        y: centerOnAxis(PANEL_HEIGHT, sourceHeight, scale, centerY - deltaY / scale),
    };
}

function clampChannel(value) {
    return Math.min(CHANNEL_MAX, Math.max(0, value));
}

// The index of the closest colour in `palette` (MATCH_PALETTE unless given).
function nearestPaletteIndex(red, green, blue, palette = MATCH_PALETTE) {
    let bestIndex = 0;
    let bestDistance = Infinity;

    for (let index = 0; index < palette.length; ++index) {
        const color = palette[index];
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

function writeBmpHeader(view) {
    view.setUint8(0, 'B'.charCodeAt(0));
    view.setUint8(1, 'M'.charCodeAt(0));
    view.setUint32(BMP_FILE_SIZE_OFFSET, BMP_FILE_SIZE, true);
    view.setUint32(BMP_PIXEL_DATA_OFFSET, BMP_HEADER_SIZE, true);
    view.setUint32(BMP_INFO_HEADER_SIZE_OFFSET, BMP_INFO_HEADER_SIZE, true);
    view.setInt32(BMP_WIDTH_OFFSET, PANEL_WIDTH, true);
    view.setInt32(BMP_HEIGHT_OFFSET, PANEL_HEIGHT, true);
    view.setUint16(BMP_PLANES_OFFSET, BMP_PLANES, true);
    view.setUint16(BMP_BITS_PER_PIXEL_OFFSET, BMP_BITS_PER_PIXEL, true);
    view.setUint32(BMP_PIXEL_DATA_SIZE_OFFSET, BMP_PIXEL_DATA_SIZE, true);
    // Reserved fields, compression, resolution and color counts stay zero.
}

// Turns panel-sized palette indices (top row first) into the bytes of a display BMP, using the
// exact DEVICE_PALETTE values.
function encodeDisplayBmp(indices) {
    const bytes = new Uint8Array(BMP_FILE_SIZE);
    writeBmpHeader(new DataView(bytes.buffer));

    for (let y = 0; y < PANEL_HEIGHT; ++y) {
        const rowOffset = BMP_HEADER_SIZE + (PANEL_HEIGHT - 1 - y) * BMP_ROW_SIZE;

        for (let x = 0; x < PANEL_WIDTH; ++x) {
            const color = DEVICE_PALETTE[indices[y * PANEL_WIDTH + x]];
            const offset = rowOffset + x * CHANNELS_RGB;

            bytes[offset] = color[2];
            bytes[offset + 1] = color[1];
            bytes[offset + 2] = color[0];
        }
    }

    return bytes;
}

// A photo id from a millisecond time: 8 lowercase base36 characters until 2059, so the device's
// sorted list shows newer photos last.
function photoId(milliseconds) {
    return milliseconds.toString(ID_RADIX);
}

// The photo id of a display BMP file name ("<id>.bmp"), or null when the device would reject it.
function photoIdFromFileName(fileName) {
    const match = PHOTO_FILE_NAME.exec(fileName);
    if (!match) {
        return null;
    }

    return match[1];
}

// Halves both sides by averaging 2 x 2 blocks (`width` and `height` even), so a dither keeps the
// colour it shows from a distance. Canvas scaling samples only some pixels and differs between
// browsers. Returns opaque RGBA (ImageData layout).
function averageHalf(rgba, width, height) {
    const halfWidth = width / 2;
    const halfHeight = height / 2;
    const half = new Uint8ClampedArray(halfWidth * halfHeight * CHANNELS_RGBA);
    const rowSize = width * CHANNELS_RGBA;

    for (let y = 0; y < halfHeight; ++y) {
        for (let x = 0; x < halfWidth; ++x) {
            const topLeft = (2 * y * width + 2 * x) * CHANNELS_RGBA;
            const target = (y * halfWidth + x) * CHANNELS_RGBA;

            for (let channel = 0; channel < CHANNELS_RGB; ++channel) {
                const sum =
                    rgba[topLeft + channel] +
                    rgba[topLeft + CHANNELS_RGBA + channel] +
                    rgba[topLeft + rowSize + channel] +
                    rgba[topLeft + rowSize + CHANNELS_RGBA + channel];
                half[target + channel] = Math.round(sum / 4);
            }
            half[target + CHANNELS_RGB] = CHANNEL_MAX;
        }
    }

    return half;
}

// The palette index of every pixel of a decoded display BMP (ImageData layout). The device only
// accepts DEVICE_PALETTE colours; the nearest one is taken in case the browser shifted a value.
function devicePaletteIndices(rgba) {
    const indices = new Uint8Array(rgba.length / CHANNELS_RGBA);
    for (let pixel = 0; pixel < indices.length; ++pixel) {
        const offset = pixel * CHANNELS_RGBA;
        indices[pixel] = nearestPaletteIndex(
            rgba[offset],
            rgba[offset + 1],
            rgba[offset + 2],
            DEVICE_PALETTE,
        );
    }

    return indices;
}

const CRC32_TABLE = makeCrc32Table();

function makeCrc32Table() {
    const table = new Uint32Array(BYTE_VALUES);
    for (let byte = 0; byte < table.length; ++byte) {
        let value = byte;
        for (let bit = 0; bit < BITS_PER_BYTE; ++bit) {
            if (value & 1) {
                value = CRC32_POLYNOMIAL ^ (value >>> 1);
            } else {
                value >>>= 1;
            }
        }
        table[byte] = value;
    }

    return table;
}

// The CRC-32 that PNG chunks carry, over `bytes`.
function crc32(bytes) {
    let crc = CRC32_ALL_BITS;
    for (const byte of bytes) {
        crc = CRC32_TABLE[(crc ^ byte) & LOW_BYTE] ^ (crc >>> BITS_PER_BYTE);
    }

    return (crc ^ CRC32_ALL_BITS) >>> 0;
}

// One PNG chunk: length, four-letter type, data and the CRC of type and data.
function pngChunk(type, data) {
    const chunk = new Uint8Array(PNG_CHUNK_OVERHEAD + data.length);
    const view = new DataView(chunk.buffer);
    view.setUint32(0, data.length);
    for (let index = 0; index < type.length; ++index) {
        chunk[PNG_FIELD_SIZE + index] = type.charCodeAt(index);
    }
    chunk.set(data, PNG_DATA_OFFSET);
    const crcEnd = PNG_DATA_OFFSET + data.length;
    view.setUint32(crcEnd, crc32(chunk.subarray(PNG_FIELD_SIZE, crcEnd)));

    return chunk;
}

// zlib-compressed bytes, as PNG's image data needs them, from the browser's built-in compressor.
async function zlibCompress(bytes) {
    const stream = new Blob([bytes]).stream().pipeThrough(new CompressionStream('deflate'));

    return new Uint8Array(await new Response(stream).arrayBuffer());
}

// Resolves with a PNG of `indices` (one per pixel, top row first) in the colours of `palette`.
// The browser's own canvas PNG is full colour and about five times larger for a dithered photo.
async function encodePalettePng(indices, width, height, palette) {
    const header = new Uint8Array(PNG_IHDR_SIZE);
    const headerView = new DataView(header.buffer);
    headerView.setUint32(0, width);
    headerView.setUint32(4, height);
    header[8] = PNG_BIT_DEPTH;
    header[9] = PNG_COLOR_TYPE_PALETTE;
    // Compression, filter method and interlace stay 0.

    const colors = new Uint8Array(palette.length * CHANNELS_RGB);
    palette.forEach((color, index) => colors.set(color, index * CHANNELS_RGB));

    const rows = new Uint8Array(height * (width + 1));
    for (let y = 0; y < height; ++y) {
        rows[y * (width + 1)] = PNG_FILTER_NONE;
        rows.set(indices.subarray(y * width, (y + 1) * width), y * (width + 1) + 1);
    }

    const parts = [
        new Uint8Array(PNG_SIGNATURE),
        pngChunk('IHDR', header),
        pngChunk('PLTE', colors),
        pngChunk('IDAT', await zlibCompress(rows)),
        pngChunk('IEND', new Uint8Array(0)),
    ];

    return new Uint8Array(await new Blob(parts).arrayBuffer());
}

// Empty or larger blobs are not worth sending: the device rejects them.
function thumbnailFitsDevice(byteCount) {
    return byteCount > 0 && byteCount <= THUMBNAIL_MAX_BYTES;
}

function previewFitsDevice(byteCount) {
    return byteCount > 0 && byteCount <= PREVIEW_MAX_BYTES;
}

// Browsers load this as a plain script; Node's tests load it as a module.
if (typeof module !== 'undefined') {
    module.exports = {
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
    };
}
