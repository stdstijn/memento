// Sending a photo, its thumbnail and its preview to the frame, and the rows that show the progress.
// editor.js uses these.

// The upload bar fills a whole block at a time; css/upload.css draws it as this many blocks.
const BAR_BLOCKS = 20;

// What uploadPicture sends: the thumbnail for the gallery and the preview for the photo sheet.
const THUMBNAIL_UPLOAD = {
    name: 'thumbnail',
    route: '/api/thumbs/',
    extension: '.jpg',
    fitsDevice: thumbnailFitsDevice,
};

const PREVIEW_UPLOAD = {
    name: 'preview',
    route: '/api/previews/',
    extension: '.png',
    fitsDevice: previewFitsDevice,
};

// The start of the frame's answer when the photo is stored but its progress is not.
const PHOTO_STORED_ANSWER = 'photo stored';

// XMLHttpRequest instead of fetch because only it reports upload progress. Resolves with true
// when the device stored the photo.
function uploadFile(file, progress, result) {
    return new Promise((resolve) => {
        const request = new XMLHttpRequest();
        request.open('POST', '/api/images');

        request.upload.addEventListener('progress', (event) => {
            if (event.lengthComputable) {
                progress.value = Math.floor((event.loaded / event.total) * BAR_BLOCKS) / BAR_BLOCKS;
                const percent = Math.round(progress.value * PERCENT_PER_WHOLE);
                result.textContent = 'Adding… ' + percent + '%';
            }
        });

        // The device checks the whole file before it answers, which takes a few seconds.
        request.upload.addEventListener('load', () => {
            result.textContent = 'Checking on the frame…';
        });

        request.addEventListener('load', () => {
            // The frame answers 500 with this text when the photo is on the card but its progress
            // could not be saved; a retry would store the photo a second time.
            const storedOnly =
                request.status === 500 && request.responseText.startsWith(PHOTO_STORED_ANSWER);

            if (request.status === 200) {
                result.textContent = 'Added to the frame';
            } else if (storedOnly) {
                result.textContent = 'Added, but the frame could not save its progress';
            } else {
                result.textContent = 'Not added (' + request.status + '): ' + request.responseText;
            }

            resolve(request.status === 200 || storedOnly);
        });

        request.addEventListener('error', () => {
            result.textContent = 'Not added: the connection was lost';
            resolve(false);
        });

        const form = new FormData();
        form.append('file', file, file.name);
        request.send(form);
    });
}

// The thumbnail scaled to `percent` of its full size as a JPEG; null when the browser could not
// encode it. High-quality smoothing averages the dither further, instead of picking pixels.
function encodeThumbnail(full, percent) {
    const canvas = document.createElement('canvas');
    canvas.width = Math.max(1, Math.round((THUMBNAIL_WIDTH * percent) / PERCENT_PER_WHOLE));
    canvas.height = Math.max(1, Math.round((THUMBNAIL_HEIGHT * percent) / PERCENT_PER_WHOLE));

    const context = canvas.getContext('2d');
    context.imageSmoothingQuality = 'high';
    context.drawImage(full, 0, 0, canvas.width, canvas.height);

    return new Promise((resolve) => canvas.toBlob(resolve, THUMBNAIL_TYPE, THUMBNAIL_QUALITY));
}

// Halves the dithered pixels to the thumbnail JPEG. Safari keeps the colour at full resolution,
// so its JPEG of the dither can be twice Chrome's: one that does not fit the device is made
// smaller, at the largest whole percent of its size that fits (binary search, about 7 encodes).
// Returns the full-size JPEG when even 1% does not fit, and null when the browser cannot encode.
async function makeThumbnail(pixels) {
    const half = averageHalf(pixels.data, pixels.width, pixels.height);

    const full = document.createElement('canvas');
    full.width = THUMBNAIL_WIDTH;
    full.height = THUMBNAIL_HEIGHT;
    full.getContext('2d').putImageData(new ImageData(half, THUMBNAIL_WIDTH, THUMBNAIL_HEIGHT), 0, 0);

    const fullBlob = await encodeThumbnail(full, PERCENT_PER_WHOLE);
    if (!fullBlob || thumbnailFitsDevice(fullBlob.size)) {
        return fullBlob;
    }

    // Every percent up to `fitting` is known to fit, every one from `tooLarge` on is not.
    let fitting = 0;
    let tooLarge = PERCENT_PER_WHOLE;
    let best = fullBlob;
    while (tooLarge - fitting > 1) {
        const percent = Math.floor((fitting + tooLarge) / 2);
        const blob = await encodeThumbnail(full, percent);
        if (!blob) {
            return null;
        }

        if (thumbnailFitsDevice(blob.size)) {
            fitting = percent;
            best = blob;
        } else {
            tooLarge = percent;
        }
    }

    return best;
}

// The dithered photo's palette indices as an exact palette PNG; resolves with null when the
// browser cannot compress (CompressionStream needs iOS 16.4 or a browser from 2023).
async function makePreview(indices) {
    if (typeof CompressionStream === 'undefined') {
        return null;
    }

    try {
        const bytes = await encodePalettePng(indices, PANEL_WIDTH, PANEL_HEIGHT, MATCH_PALETTE);
        return new Blob([bytes], { type: PREVIEW_TYPE });
    } catch (error) {
        console.warn('Preview not made:', error);
        return null;
    }
}

// Sent after the photo as its own request; `picture` is THUMBNAIL_UPLOAD or PREVIEW_UPLOAD. One
// that fails leaves the photo without that picture, and only then does the row say so.
async function uploadPicture(id, blob, picture, result) {
    if (!blob) {
        result.append('; no ' + picture.name + ' (could not be made)');
        return;
    }
    if (!picture.fitsDevice(blob.size)) {
        result.append('; no ' + picture.name + ' (' + blob.size + ' bytes is too large)');
        return;
    }

    const form = new FormData();
    form.append('file', blob, id + picture.extension);

    try {
        const response = await fetch(picture.route + id, { method: 'POST', body: form });
        if (!response.ok) {
            const text = await response.text();
            result.append('; ' + picture.name + ' failed (' + response.status + '): ' + text);
            return;
        }
    } catch (error) {
        result.append('; ' + picture.name + ' failed: ' + error.message);
    }
}

// Makes and uploads both pictures, one after another.
async function uploadPictures(id, pixels, indices, result) {
    const thumbnail = await makeThumbnail(pixels);
    const preview = await makePreview(indices);

    await uploadPicture(id, thumbnail, THUMBNAIL_UPLOAD, result);
    await uploadPicture(id, preview, PREVIEW_UPLOAD, result);
}

// A row on top of the others, so the newest upload is the one in view.
function addUploadRow(rows, label) {
    // Starts at 0: without a value the bar is indeterminate, which some browsers draw full.
    const progress = document.createElement('progress');
    progress.value = 0;

    const result = document.createElement('span');
    result.className = 'upload-result';
    result.textContent = 'Waiting…';

    const name = document.createElement('span');
    name.className = 'upload-name';
    name.textContent = label;

    const head = document.createElement('span');
    head.className = 'upload-head';
    head.append(name);

    const item = document.createElement('li');
    item.append(head, result, progress);
    rows.prepend(item);

    return { head, progress, result };
}

// Adds "See it" to an upload row: it opens the photo's sheet over the Add tab, so closing it
// returns to the rows. A photo deleted since then takes its link away when tapped.
function offerSeeIt(row, id) {
    const link = document.createElement('button');

    link.className = 'text-link';
    link.textContent = 'See it';

    link.addEventListener('click', () => {
        const item = list.querySelector('[data-id="' + id + '"]');
        if (item) {
            openSheet(item);
        } else {
            link.remove();
        }
    });

    row.head.append(link);
}
