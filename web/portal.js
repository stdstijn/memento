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

// Bars and transparent areas get this color on purpose instead of transparent black.
const BACKGROUND_COLOR = 'white';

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

function drawFitted(bitmap) {
    const context = preview.getContext('2d');
    context.fillStyle = BACKGROUND_COLOR;
    context.fillRect(0, 0, PANEL_WIDTH, PANEL_HEIGHT);

    const area = fitRectangle(bitmap.width, bitmap.height);
    context.imageSmoothingQuality = 'high';
    context.drawImage(bitmap, area.x, area.y, area.width, area.height);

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

// The decode and dither times are shown because phones may be slow with big photos.
async function previewPicked() {
    const file = photoPicker.files[0];
    uploadConvertedButton.hidden = true;
    withdrawDownload();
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

    const sourceSize = bitmap.width + 'x' + bitmap.height;
    const context = drawFitted(bitmap);
    bitmap.close();

    const pixels = context.getImageData(0, 0, PANEL_WIDTH, PANEL_HEIGHT);
    const ditherStart = performance.now();
    const indices = ditherToIndices(pixels.data, PANEL_WIDTH, PANEL_HEIGHT);
    const ditherMs = Math.round(performance.now() - ditherStart);

    paintIndices(indices, MATCH_PALETTE, pixels.data);
    context.putImageData(pixels, 0, 0);
    offerDownload(indices);

    convertedIndices = indices;
    convertedName = file.name;
    uploadConvertedButton.hidden = false;

    previewInfo.textContent =
        file.name + ' (' + sourceSize + '): ' +
        'decoded in ' + decodeMs + ' ms, ' +
        'dithered in ' + ditherMs + ' ms.';
}

picker.addEventListener('change', uploadPicked);
photoPicker.addEventListener('change', previewPicked);
uploadConvertedButton.addEventListener('click', uploadConverted);
load();
