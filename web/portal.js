const status = document.getElementById('status');
const message = document.getElementById('message');
const list = document.getElementById('images');
const picker = document.getElementById('picker');
const uploads = document.getElementById('uploads');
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

function getJson(url) {
    return fetch(url).then((response) => {
        if (!response.ok) {
            throw new Error('status ' + response.status);
        }

        return response.json();
    });
}

function describeFreeSpace(bytes) {
    if (bytes === null) {
        return 'SD free space unknown';
    }

    return (bytes / 1e9).toFixed(1) + ' GB free on the SD card';
}

function deletePhoto(id) {
    if (!confirm('Delete photo ' + id + '?')) {
        return;
    }

    fetch('/api/images/' + id, { method: 'DELETE' })
        .then((response) =>
            response.text().then((text) => {
                if (!response.ok) {
                    alert('Delete failed: ' + text);
                }
            })
        )
        .catch((error) => {
            alert('Delete failed: ' + error.message);
        })
        .then(load);
}

function showList(ids) {
    message.textContent = ids.length + ' photos';
    list.replaceChildren();

    for (const id of ids) {
        const view = document.createElement('a');
        view.href = '/images/' + id + '.bmp';
        view.textContent = 'view';

        const remove = document.createElement('button');
        remove.textContent = 'delete';
        remove.addEventListener('click', () => deletePhoto(id));

        const item = document.createElement('li');
        item.append(id + ' ', view, ' ', remove);
        list.appendChild(item);
    }
}

// The device serves one request at a time, so the status is asked for after the list.
function load() {
    return getJson('/api/images')
        .then(showList)
        .catch((error) => {
            message.textContent = 'Photos could not be loaded (' + error.message + ').';
        })
        .then(() => getJson('/api/status'))
        .then((info) => {
            status.textContent =
                info.count + ' of ' + info.max + ' photos, ' +
                info.shown + ' shown this round, ' +
                'battery ' + info.battery_mv + ' mV, ' +
                describeFreeSpace(info.sd_free_bytes) + '.';
        })
        .catch((error) => {
            status.textContent = 'Status could not be loaded (' + error.message + ').';
        });
}

// XMLHttpRequest instead of fetch because only it reports upload progress.
function uploadFile(file, progress, result) {
    return new Promise((resolve) => {
        const request = new XMLHttpRequest();
        request.open('POST', '/api/images');

        request.upload.addEventListener('progress', (event) => {
            if (event.lengthComputable) {
                progress.value = event.loaded / event.total;
            }
        });

        // The device checks the whole file before it answers, which takes a few seconds.
        request.upload.addEventListener('load', () => {
            result.textContent = 'checking on the device…';
        });

        request.addEventListener('load', () => {
            result.textContent = request.responseText;
            if (request.status !== 200) {
                result.textContent = 'failed (' + request.status + '): ' + request.responseText;
            }

            resolve();
        });

        request.addEventListener('error', () => {
            result.textContent = 'failed: connection lost';
            resolve();
        });

        const form = new FormData();
        form.append('file', file, file.name);
        request.send(form);
    });
}

function addUploadRow(rows, label) {
    const progress = document.createElement('progress');
    const result = document.createElement('span');
    result.textContent = 'waiting';

    const item = document.createElement('li');
    item.append(label + ' ', progress, ' ', result);
    rows.appendChild(item);

    return { progress, result };
}

// The device serves one request at a time, so the files go one after another.
async function uploadPicked() {
    const files = Array.from(picker.files);
    picker.disabled = true;
    uploads.replaceChildren();

    const rows = files.map((file) => addUploadRow(uploads, file.name));

    for (let index = 0; index < files.length; ++index) {
        await uploadFile(files[index], rows[index].progress, rows[index].result);
    }

    picker.value = '';
    picker.disabled = false;
    await load();
}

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

    await uploadFile(file, row.progress, row.result);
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

picker.addEventListener('change', uploadPicked);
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
load();
