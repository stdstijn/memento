const status = document.getElementById('status');
const problem = document.getElementById('problem');
const message = document.getElementById('message');
const list = document.getElementById('images');
const picker = document.getElementById('picker');
const uploads = document.getElementById('uploads');

// Raised by every load(), so a thumbnail queue from an older list stops.
let thumbnailGeneration = 0;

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

// The photo on the panel is marked in the list; its id is in the status.
function markCurrent(id) {
    for (const item of list.children) {
        if (item.dataset.id === id) {
            item.append(' (on the frame now)');
        }
    }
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

        const placeholder = document.createElement('span');
        placeholder.className = 'thumbnail-placeholder';
        placeholder.textContent = '(no picture)';

        const item = document.createElement('li');
        item.dataset.id = id;
        item.append(placeholder, ' ', id + ' ', view, ' ', remove);
        list.appendChild(item);
    }
}

// Resolves with the loaded image, or null when the photo has no thumbnail.
function fetchThumbnail(id) {
    return new Promise((resolve) => {
        const image = new Image();
        image.addEventListener('load', () => resolve(image));
        image.addEventListener('error', () => resolve(null));
        image.src = '/thumbs/' + id + '.jpg';
    });
}

// The device serves one request at a time, so thumbnails are fetched one after another instead
// of by the browser's parallel image loading.
async function loadThumbnails(generation) {
    for (const item of Array.from(list.children)) {
        const placeholder = item.querySelector('.thumbnail-placeholder');
        if (!placeholder) {
            continue;
        }

        const image = await fetchThumbnail(item.dataset.id);
        if (generation !== thumbnailGeneration) {
            return;
        }
        if (image) {
            image.className = 'thumbnail';
            image.alt = '';
            placeholder.replaceWith(image);
        }
    }
}

// The device serves one request at a time, so the status is asked for after the list and the
// thumbnails after the status.
function load() {
    thumbnailGeneration += 1;
    const generation = thumbnailGeneration;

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
            problem.hidden = info.last_problem === null;
            problem.textContent = 'Last problem: ' + info.last_problem;
            markCurrent(info.current);
        })
        .catch((error) => {
            status.textContent = 'Status could not be loaded (' + error.message + ').';
        })
        .then(() => loadThumbnails(generation));
}

// XMLHttpRequest instead of fetch because only it reports upload progress. Resolves with true
// when the device stored the photo.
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

            resolve(request.status === 200);
        });

        request.addEventListener('error', () => {
            result.textContent = 'failed: connection lost';
            resolve(false);
        });

        const form = new FormData();
        form.append('file', file, file.name);
        request.send(form);
    });
}

// Draws the dithered preview or a decoded display BMP at thumbnail size; resolves with the JPEG,
// or null when the browser could not encode it.
function makeThumbnail(source) {
    const canvas = document.createElement('canvas');
    canvas.width = THUMBNAIL_WIDTH;
    canvas.height = THUMBNAIL_HEIGHT;

    const context = canvas.getContext('2d');
    context.imageSmoothingQuality = 'high';
    context.drawImage(source, 0, 0, THUMBNAIL_WIDTH, THUMBNAIL_HEIGHT);

    return new Promise((resolve) => canvas.toBlob(resolve, THUMBNAIL_TYPE, THUMBNAIL_QUALITY));
}

// The browser decodes a picked display BMP for its thumbnail; null when it cannot read it.
async function thumbnailFromFile(file) {
    try {
        const bitmap = await createImageBitmap(file);
        const thumbnail = await makeThumbnail(bitmap);
        bitmap.close();
        return thumbnail;
    } catch (error) {
        return null;
    }
}

// Sent after the photo as its own request; a thumbnail that fails leaves the photo without one.
async function uploadThumbnail(id, thumbnail, result) {
    if (!thumbnail) {
        result.append('; no thumbnail (could not be made)');
        return;
    }
    if (!thumbnailFitsDevice(thumbnail.size)) {
        result.append('; no thumbnail (' + thumbnail.size + ' bytes is too large)');
        return;
    }

    const form = new FormData();
    form.append('file', thumbnail, id + '.jpg');

    try {
        const response = await fetch('/api/thumbs/' + id, { method: 'POST', body: form });
        if (!response.ok) {
            const text = await response.text();
            result.append('; thumbnail failed (' + response.status + '): ' + text);
            return;
        }

        result.append('; thumbnail uploaded');
    } catch (error) {
        result.append('; thumbnail failed: ' + error.message);
    }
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
        const file = files[index];
        const row = rows[index];
        const uploaded = await uploadFile(file, row.progress, row.result);
        const id = photoIdFromFileName(file.name);

        if (uploaded && id) {
            await uploadThumbnail(id, await thumbnailFromFile(file), row.result);
        }
    }

    picker.value = '';
    picker.disabled = false;
    await load();
}

picker.addEventListener('change', uploadPicked);
load();
