// The photo editor: convert, fit, fill, zoom, drag, download and upload. It uses functions and
// elements of portal.js, which the page loads first.

// ---- Elements ----

const photoPicker = document.getElementById('photo-picker');
const previewCanvas = document.getElementById('preview');
const download = document.getElementById('download');
const uploadConvertedButton = document.getElementById('upload-converted');
const convertedUploads = document.getElementById('converted-uploads');
const fitButton = document.getElementById('fit-photo');
const fillButton = document.getElementById('fill-photo');
const zoomSlider = document.getElementById('zoom');
const editorPanel = document.getElementById('editor');
const chooseArea = document.getElementById('photo-choose');
const chooseNote = document.getElementById('photo-choose-note');
const chooseTitle = document.getElementById('photo-choose-title');
const dragHint = document.getElementById('drag-hint');
const newCaption = document.getElementById('new-caption');
const newCaptionNote = document.getElementById('new-caption-note');

// ---- Constants and state ----

// Bars and transparent areas get this color on purpose instead of transparent black.
const BACKGROUND_COLOR = 'white';

// The picked photo, kept so that zooming can draw it again.
let photo = null;

// Set while the zoom moves. The slider's change event only fires when the value differs from the
// one at the start, so zooming back to it would otherwise never dither again.
let ditherPending = false;

// The last conversion, kept for the Upload button.
let convertedIndices = null;
// The dithered preview, put back after showing the original without dithering again.
let convertedPixels = null;

// Two ids from the same millisecond would collide on the device, so each id is at least one
// millisecond after the previous one.
let lastIdTime = 0;

// The pointers on the preview by id, with where each was last seen: one drags, two pinch.
const pointers = new Map();

// The finger distance and zoom when a pinch started.
let pinch = null;

// Holding the preview this long without moving shows the original photo until the finger lifts.
const HOLD_MILLISECONDS = 400;
const HOLD_MOVE_PIXELS = 6;
let holdTimer = null;
let holdStart = null;
let showingOriginal = false;

// Each wheel step zooms by this factor per pixel of scroll; the dither waits until it stops.
const WHEEL_ZOOM_PER_PIXEL = 0.002;
const WHEEL_DITHER_DELAY_MILLISECONDS = 250;
// Some browsers report the wheel in lines instead of pixels.
const WHEEL_LINE_PIXELS = 16;
let wheelTimer = null;

// ---- Drawing ----

// A camera photo can have 50 megapixels; it is reduced once to what the deepest zoom still shows
// at full panel resolution, so redrawing stays fast and the tab keeps its memory.
function workingCopy(bitmap) {
    const scale = Math.min(1, coverScale(bitmap.width, bitmap.height) * MAXIMUM_ZOOM);
    const copy = document.createElement('canvas');
    copy.width = Math.round(bitmap.width * scale);
    copy.height = Math.round(bitmap.height * scale);

    const context = copy.getContext('2d');
    context.imageSmoothingQuality = 'high';
    context.drawImage(bitmap, 0, 0, copy.width, copy.height);

    return copy;
}

function drawPhoto() {
    const context = previewCanvas.getContext('2d');
    context.fillStyle = BACKGROUND_COLOR;
    context.fillRect(0, 0, PANEL_WIDTH, PANEL_HEIGHT);
    context.imageSmoothingQuality = 'high';

    const image = photo.image;
    const area = placePhoto(image.width, image.height, photo.zoom, photo.centerX, photo.centerY);
    context.drawImage(image, area.x, area.y, area.width, area.height);

    photo.draggable = area.width > PANEL_WIDTH || area.height > PANEL_HEIGHT;
    showDragHint();

    return context;
}

// The preview never scrolls the page (portal.css), so a finger on it can pinch, drag or hold.
function showDragHint() {
    if (photo.draggable) {
        dragHint.textContent = 'Drag to move, pinch to zoom, hold to see the original.';
        previewCanvas.style.cursor = 'grab';
    } else {
        dragHint.textContent = 'Pinch to zoom in, hold to see the original.';
        previewCanvas.style.cursor = '';
    }
}

// ---- Converting the photo ----

// Dithers the drawn photo and offers it for upload and download.
function convertPhoto() {
    withdrawConverted();
    const context = drawPhoto();
    const pixels = context.getImageData(0, 0, PANEL_WIDTH, PANEL_HEIGHT);

    const ditherStart = performance.now();
    const indices = ditherToIndices(pixels.data, PANEL_WIDTH, PANEL_HEIGHT);
    const ditherMilliseconds = Math.round(performance.now() - ditherStart);

    paintIndices(indices, MATCH_PALETTE, pixels.data);
    context.putImageData(pixels, 0, 0);
    convertedPixels = pixels;
    offerDownload(indices);

    convertedIndices = indices;
    uploadConvertedButton.hidden = false;

    // In the browser console only: phones may be slow with big photos.
    console.log(
        photo.name + ' (' + photo.sourceSize + '): ' +
        'decoded in ' + photo.decodeMilliseconds + ' ms, ' +
        'dithered in ' + ditherMilliseconds + ' ms.');
}

// While the zoom moves, the preview shows the undithered photo; the old conversion no longer
// matches it, so it cannot be uploaded until the next dither.
function withdrawConverted() {
    uploadConvertedButton.hidden = true;
    withdrawDownload();
}

function withdrawDownload() {
    download.hidden = true;
    if (download.href) {
        URL.revokeObjectURL(download.href);
        download.removeAttribute('href');
    }
}

// Named like an uploaded photo, so the saved copy can go onto the card as it is.
function offerDownload(indices) {
    const blob = new Blob([encodeDisplayBmp(indices)], { type: 'image/bmp' });

    download.href = URL.createObjectURL(blob);
    download.download = nextPhotoId() + '.bmp';
    download.hidden = false;
}

function nextPhotoId() {
    lastIdTime = Math.max(Date.now(), lastIdTime + 1);
    return photoId(lastIdTime);
}

async function previewPicked() {
    const file = photoPicker.files[0];
    withdrawConverted();
    if (!file) {
        return;
    }

    const decodeStart = performance.now();
    let bitmap;
    try {
        // 'from-image' turns the photo upright from its EXIF orientation.
        bitmap = await createImageBitmap(file, { imageOrientation: 'from-image' });
    } catch (error) {
        console.warn('This photo could not be read (' + error.message + ').');
        showToast('This photo could not be read');
        return;
    }
    const decodeMilliseconds = Math.round(performance.now() - decodeStart);

    const image = workingCopy(bitmap);
    photo = {
        image,
        name: file.name,
        sourceSize: bitmap.width + 'x' + bitmap.height,
        decodeMilliseconds,
        minimumZoom: minimumZoom(image.width, image.height),
        zoom: 1,
        centerX: image.width / 2,
        centerY: image.height / 2,
        draggable: false,
    };
    bitmap.close();

    zoomSlider.min = photo.minimumZoom;
    fitButton.disabled = false;
    fillButton.disabled = false;
    zoomSlider.disabled = false;
    chooseArea.hidden = true;
    chooseNote.hidden = true;
    editorPanel.hidden = false;
    fitPhoto();
}

// ---- Uploading ----

// The editor closes for the upload, so its row sits right under the choose area; it opens again
// when the photo was not added, with the button back to try once more.
async function uploadConverted() {
    const caption = cleanCaption(newCaption.value);
    if (captionBytes(caption) > CAPTION_MAX_BYTES) {
        showToast('The caption is too long');
        return;
    }
    uploadConvertedButton.hidden = true;
    editorPanel.hidden = true;
    chooseTitle.textContent = 'Add another photo';
    chooseArea.hidden = false;

    // The field is for the next photo from here on; it comes back only if this upload fails.
    newCaption.value = '';
    showNewCaptionCount();

    const id = nextPhotoId();
    const file = new File([encodeDisplayBmp(convertedIndices)], id + '.bmp', { type: 'image/bmp' });
    let label = caption;
    if (label === '') {
        label = 'Your photo';
    }
    const row = addUploadRow(convertedUploads, label);
    // Kept first: a new conversion may replace them during the upload.
    const pixels = convertedPixels;
    const indices = convertedIndices;

    const uploaded = await uploadFile(file, row.progress, row.result);
    if (!uploaded) {
        showToast('The photo could not be added');
        chooseArea.hidden = true;
        editorPanel.hidden = false;
        uploadConvertedButton.hidden = false;
        if (newCaption.value === '') {
            newCaption.value = caption;
            showNewCaptionCount();
        }
        await load();
        return;
    }

    await uploadPictures(id, pixels, indices, row.result);
    await uploadCaption(id, caption, row.result);
    showToast('Added to the frame');
    await load();
    offerSeeIt(row, id);
}

// Saved last, after the photo and its pictures; one that fails leaves the photo without it.
async function uploadCaption(id, caption, result) {
    if (caption === '') {
        return;
    }

    const problem = await saveCaption(id, caption);
    if (problem) {
        result.append('; caption failed (' + problem + ')');
    }
}

function showNewCaptionCount() {
    showCaptionCount(newCaptionNote, cleanCaption(newCaption.value));
    newCaptionNote.hidden = newCaptionNote.textContent === '';
}

// ---- Zoom and modes ----

function setZoom(zoom) {
    photo.zoom = zoom;
    zoomSlider.value = zoom;
    convertPhoto();
}

function centerPhoto() {
    photo.centerX = photo.image.width / 2;
    photo.centerY = photo.image.height / 2;
}

// Keeps the dragged position within what the current zoom can show.
function movePhoto(deltaX, deltaY) {
    const image = photo.image;
    const center = panCenter(
        image.width, image.height, photo.zoom, photo.centerX, photo.centerY, deltaX, deltaY);

    photo.centerX = center.x;
    photo.centerY = center.y;
}

// Fit or Fill shows as selected until the zoom moves away from it.
function markMode(selectedButton) {
    fitButton.classList.toggle('selected', selectedButton === fitButton);
    fillButton.classList.toggle('selected', selectedButton === fillButton);
}

// A new photo starts fitted, so nothing is cut off until a crop is chosen.
function fitPhoto() {
    centerPhoto();
    setZoom(photo.minimumZoom);
    markMode(fitButton);
}

// The exact cover is one tap away because the slider alone can hardly find it again.
function fillPhoto() {
    centerPhoto();
    setZoom(1);
    markMode(fillButton);
}

// Shows the undithered photo at a new zoom; the dither follows when the gesture ends.
function changeZoom(zoom) {
    photo.zoom = clamp(zoom, photo.minimumZoom, MAXIMUM_ZOOM);
    zoomSlider.value = photo.zoom;
    markMode(null);
    movePhoto(0, 0);
    ditherPending = true;
    withdrawConverted();
    drawPhoto();
}

function zoomMoved() {
    if (photo) {
        changeZoom(Number(zoomSlider.value));
    }
}

function zoomReleased() {
    if (ditherPending) {
        ditherPending = false;
        convertPhoto();
    }
}

function wheelZoomed(event) {
    if (!photo) {
        return;
    }

    event.preventDefault();
    let pixels = event.deltaY;
    if (event.deltaMode === WheelEvent.DOM_DELTA_LINE) {
        pixels *= WHEEL_LINE_PIXELS;
    }
    changeZoom(photo.zoom * Math.exp(-pixels * WHEEL_ZOOM_PER_PIXEL));
    clearTimeout(wheelTimer);
    wheelTimer = setTimeout(zoomReleased, WHEEL_DITHER_DELAY_MILLISECONDS);
}

// ---- Pointer gestures ----

function fingerDistance() {
    const [first, second] = Array.from(pointers.values());
    return Math.hypot(first.x - second.x, first.y - second.y);
}

function pointerStarted(event) {
    if (!photo) {
        return;
    }

    pointers.set(event.pointerId, { x: event.clientX, y: event.clientY });
    previewCanvas.setPointerCapture(event.pointerId);

    if (pointers.size === 1) {
        holdStart = { x: event.clientX, y: event.clientY };
        holdTimer = setTimeout(showOriginal, HOLD_MILLISECONDS);
    } else {
        cancelHold();
    }

    if (pointers.size === 2) {
        pinch = { distance: fingerDistance(), zoom: photo.zoom };
    }
}

function cancelHold() {
    clearTimeout(holdTimer);
    holdTimer = null;
}

// Draws the photo without dithering; the conversion and its buttons stay as they are.
function showOriginal() {
    holdTimer = null;
    showingOriginal = true;
    drawPhoto();
    dragHint.textContent = 'The original photo. Let go to see the frame again.';
}

// Puts the dithered preview back, unless a drag or pinch changed it and a new dither follows.
function hideOriginal() {
    showingOriginal = false;
    if (!ditherPending && convertedPixels) {
        previewCanvas.getContext('2d').putImageData(convertedPixels, 0, 0);
        showDragHint();
    }
}

// The preview may be shown smaller than its 600 pixels, so pointer distances are rescaled.
function dragBy(last, event) {
    const panelPixelsPerCssPixel = PANEL_WIDTH / previewCanvas.getBoundingClientRect().width;
    const deltaX = (event.clientX - last.x) * panelPixelsPerCssPixel;
    const deltaY = (event.clientY - last.y) * panelPixelsPerCssPixel;

    movePhoto(deltaX, deltaY);
    ditherPending = true;
    withdrawConverted();
    drawPhoto();
}

function pointerMoved(event) {
    const last = pointers.get(event.pointerId);
    if (!last) {
        return;
    }

    const previous = { x: last.x, y: last.y };
    last.x = event.clientX;
    last.y = event.clientY;

    const movedSinceDown = Math.hypot(event.clientX - holdStart.x, event.clientY - holdStart.y);
    if (holdTimer && movedSinceDown > HOLD_MOVE_PIXELS) {
        cancelHold();
    }

    if (pinch && pointers.size === 2 && pinch.distance > 0) {
        changeZoom(pinch.zoom * (fingerDistance() / pinch.distance));
    } else if (!pinch && pointers.size === 1 && photo.draggable) {
        dragBy(previous, event);
    }
}

// Same pending dither as the zoom slider, once the last finger lifts. A pinch stays a pinch until
// then, so the finger left over does not jerk the photo.
function pointerEnded(event) {
    if (!pointers.delete(event.pointerId)) {
        return;
    }

    if (pointers.size === 0) {
        pinch = null;
        cancelHold();
        if (showingOriginal) {
            hideOriginal();
        }
        zoomReleased();
    }
}

// ---- Wiring ----

newCaption.addEventListener('input', showNewCaptionCount);
photoPicker.addEventListener('change', previewPicked);
uploadConvertedButton.addEventListener('click', uploadConverted);

fitButton.addEventListener('click', fitPhoto);
fillButton.addEventListener('click', fillPhoto);
zoomSlider.addEventListener('input', zoomMoved);
zoomSlider.addEventListener('change', zoomReleased);
zoomSlider.addEventListener('pointerup', zoomReleased);
zoomSlider.max = MAXIMUM_ZOOM;

previewCanvas.addEventListener('pointerdown', pointerStarted);
previewCanvas.addEventListener('pointermove', pointerMoved);
previewCanvas.addEventListener('pointerup', pointerEnded);
previewCanvas.addEventListener('pointercancel', pointerEnded);
previewCanvas.addEventListener('wheel', wheelZoomed, { passive: false });
previewCanvas.addEventListener('contextmenu', (event) => event.preventDefault());
