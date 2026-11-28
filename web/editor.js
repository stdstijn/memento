// The photo editor: convert, fit, fill, zoom, drag, download and upload. It uses uploadFile,
// addUploadRow, makeThumbnail, uploadThumbnail and load from portal.js, which the page loads first.

const photoPicker = document.getElementById('photo-picker');
const preview = document.getElementById('preview');
const previewInfo = document.getElementById('preview-info');
const download = document.getElementById('download');
const uploadConvertedButton = document.getElementById('upload-converted');
const convertedUploads = document.getElementById('converted-uploads');
const fitButton = document.getElementById('fit-photo');
const fillButton = document.getElementById('fill-photo');
const zoomSlider = document.getElementById('zoom');

// Bars and transparent areas get this color on purpose instead of transparent black.
const BACKGROUND_COLOR = 'white';

// The picked photo, kept so that zooming can draw it again.
let photo = null;

// Set while the zoom moves. The slider's change event only fires when the value differs from the
// one at the start, so zooming back to it would otherwise never dither again.
let ditherPending = false;

// The pointer that drags the photo, and where it was last seen.
let drag = null;

// The last conversion, kept for the Upload button.
let convertedIndices = null;
let convertedName = '';

// Two ids from the same millisecond would collide on the device, so each id is at least one
// millisecond after the previous one.
let lastIdTime = 0;

// A camera photo can have 50 megapixels; it is reduced once to the size the deepest zoom still
// shows at full panel resolution, so that redrawing stays fast and the tab keeps its memory.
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
    const context = preview.getContext('2d');
    context.fillStyle = BACKGROUND_COLOR;
    context.fillRect(0, 0, PANEL_WIDTH, PANEL_HEIGHT);
    context.imageSmoothingQuality = 'high';

    const image = photo.image;
    const area = placePhoto(image.width, image.height, photo.zoom, photo.centerX, photo.centerY);
    context.drawImage(image, area.x, area.y, area.width, area.height);

    // Over a photo that can be dragged a finger drags it instead of scrolling the page.
    photo.draggable = area.width > PANEL_WIDTH || area.height > PANEL_HEIGHT;
    if (photo.draggable) {
        preview.style.touchAction = 'none';
        preview.style.cursor = 'grab';
    } else {
        preview.style.touchAction = '';
        preview.style.cursor = '';
    }

    return context;
}

function nextPhotoId() {
    lastIdTime = Math.max(Date.now(), lastIdTime + 1);
    return photoId(lastIdTime);
}

// Named like an upload, so the downloaded file can go through "Add photos" unchanged.
function offerDownload(indices) {
    const blob = new Blob([encodeDisplayBmp(indices)], { type: 'image/bmp' });

    download.href = URL.createObjectURL(blob);
    download.download = nextPhotoId() + '.bmp';
    download.hidden = false;
}

// The button hides until the next conversion, so one photo is not uploaded twice by accident.
async function uploadConverted() {
    uploadConvertedButton.hidden = true;

    const id = nextPhotoId();
    const file = new File([encodeDisplayBmp(convertedIndices)], id + '.bmp', { type: 'image/bmp' });
    const row = addUploadRow(convertedUploads, convertedName + ' as ' + id);
    // Made first: the preview still shows this conversion, but may change during the upload.
    const thumbnail = await makeThumbnail(preview);

    const uploaded = await uploadFile(file, row.progress, row.result);
    if (uploaded) {
        await uploadThumbnail(id, thumbnail, row.result);
    }
    await load();
}

function withdrawDownload() {
    download.hidden = true;
    if (download.href) {
        URL.revokeObjectURL(download.href);
        download.removeAttribute('href');
    }
}

// While the zoom moves, the preview shows the undithered photo; the old conversion no longer
// matches it, so it cannot be uploaded until the next dither.
function withdrawConverted() {
    uploadConvertedButton.hidden = true;
    withdrawDownload();
}

// The decode and dither times are shown because phones may be slow with big photos.
function convertPhoto() {
    withdrawConverted();
    const context = drawPhoto();
    const pixels = context.getImageData(0, 0, PANEL_WIDTH, PANEL_HEIGHT);

    const ditherStart = performance.now();
    const indices = ditherToIndices(pixels.data, PANEL_WIDTH, PANEL_HEIGHT);
    const ditherMs = Math.round(performance.now() - ditherStart);

    paintIndices(indices, MATCH_PALETTE, pixels.data);
    context.putImageData(pixels, 0, 0);
    offerDownload(indices);

    convertedIndices = indices;
    convertedName = photo.name;
    uploadConvertedButton.hidden = false;

    previewInfo.textContent =
        photo.name + ' (' + photo.sourceSize + '): ' +
        'decoded in ' + photo.decodeMs + ' ms, ' +
        'dithered in ' + ditherMs + ' ms.';
}

async function previewPicked() {
    const file = photoPicker.files[0];
    withdrawConverted();
    if (!file) {
        return;
    }

    previewInfo.textContent = 'converting…';

    const decodeStart = performance.now();
    let bitmap;
    try {
        // 'from-image' turns the photo upright from its EXIF orientation.
        bitmap = await createImageBitmap(file, { imageOrientation: 'from-image' });
    } catch (error) {
        previewInfo.textContent = 'This photo could not be read (' + error.message + ').';
        return;
    }
    const decodeMs = Math.round(performance.now() - decodeStart);

    const image = workingCopy(bitmap);
    photo = {
        image,
        name: file.name,
        sourceSize: bitmap.width + 'x' + bitmap.height,
        decodeMs,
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
    fitPhoto();
}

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

// A new photo starts fitted, so nothing is cut off until a crop is chosen.
function fitPhoto() {
    centerPhoto();
    setZoom(photo.minimumZoom);
}

// The exact cover is one tap away because the slider alone can hardly find it again.
function fillPhoto() {
    centerPhoto();
    setZoom(1);
}

function zoomMoved() {
    if (photo) {
        photo.zoom = Number(zoomSlider.value);
        movePhoto(0, 0);
        ditherPending = true;
        withdrawConverted();
        drawPhoto();
    }
}

function zoomReleased() {
    if (ditherPending) {
        ditherPending = false;
        convertPhoto();
    }
}

function dragStarted(event) {
    if (!photo || !photo.draggable || drag) {
        return;
    }

    drag = { pointerId: event.pointerId, x: event.clientX, y: event.clientY };
    preview.setPointerCapture(event.pointerId);
}

// The preview may be shown smaller than its 600 pixels, so pointer distances are rescaled.
function dragMoved(event) {
    if (!drag || event.pointerId !== drag.pointerId) {
        return;
    }

    const panelPixelsPerCssPixel = PANEL_WIDTH / preview.getBoundingClientRect().width;
    const deltaX = (event.clientX - drag.x) * panelPixelsPerCssPixel;
    const deltaY = (event.clientY - drag.y) * panelPixelsPerCssPixel;
    drag.x = event.clientX;
    drag.y = event.clientY;

    movePhoto(deltaX, deltaY);
    ditherPending = true;
    withdrawConverted();
    drawPhoto();
}

// Same pending dither as the zoom slider.
function dragEnded(event) {
    if (!drag || event.pointerId !== drag.pointerId) {
        return;
    }

    drag = null;
    zoomReleased();
}

photoPicker.addEventListener('change', previewPicked);
uploadConvertedButton.addEventListener('click', uploadConverted);
fitButton.addEventListener('click', fitPhoto);
fillButton.addEventListener('click', fillPhoto);
zoomSlider.addEventListener('input', zoomMoved);
zoomSlider.addEventListener('change', zoomReleased);
zoomSlider.addEventListener('pointerup', zoomReleased);
zoomSlider.max = MAXIMUM_ZOOM;
preview.addEventListener('pointerdown', dragStarted);
preview.addEventListener('pointermove', dragMoved);
preview.addEventListener('pointerup', dragEnded);
preview.addEventListener('pointercancel', dragEnded);
