const status = document.getElementById('status');
const problem = document.getElementById('problem');
const message = document.getElementById('message');
const list = document.getElementById('images');
const picker = document.getElementById('picker');
const uploads = document.getElementById('uploads');
const sheet = document.getElementById('photo-sheet');
const sheetPicture = document.getElementById('sheet-picture');
const sheetName = document.getElementById('sheet-name');
const sheetCurrent = document.getElementById('sheet-current');
const sheetView = document.getElementById('sheet-view');
const sheetActions = document.getElementById('sheet-actions');
const sheetConfirm = document.getElementById('sheet-confirm');
const toast = document.getElementById('toast');
const headerCount = document.getElementById('header-count');
const infoTab = document.querySelector('.tab[data-view="view-info"]');
const finishButton = document.getElementById('finish');
const finishedScreen = document.getElementById('finished');

// Converted photo ids are 8 base-36 digits; earlier times are not from this portal.
const TIME_ID_LENGTH = 8;
const EARLIEST_PHOTO_TIME = Date.UTC(2024, 0, 1);
const DAY_MILLISECONDS = 24 * 60 * 60 * 1000;
const TOAST_MILLISECONDS = 3000;
const SVG_NAMESPACE = 'http://www.w3.org/2000/svg';

// Rough levels for a single lithium cell, not measured on this frame's battery.
const BATTERY_FULL_MV = 3900;
const BATTERY_HALF_MV = 3600;
const HOUR_SECONDS = 60 * 60;
const DAY_SECONDS = 24 * HOUR_SECONDS;

// Raised by every load(), so a thumbnail queue from an older list stops.
let thumbnailGeneration = 0;

// The photo the sheet shows, and the timer that hides the toast.
let sheetId = null;
let toastTimer = null;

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
        return 'unknown';
    }

    return (bytes / 1e9).toFixed(1) + ' GB';
}

function describeInterval(seconds) {
    if (seconds % DAY_SECONDS === 0) {
        const days = seconds / DAY_SECONDS;
        if (days === 1) {
            return 'every day';
        }
        return 'every ' + days + ' days';
    }
    if (seconds % HOUR_SECONDS === 0) {
        return 'every ' + seconds / HOUR_SECONDS + ' h';
    }

    return 'every ' + Math.round(seconds / 60) + ' min';
}

// Returns the level name and how much of the battery icon is filled.
function batteryLevel(millivolts) {
    if (millivolts >= BATTERY_FULL_MV) {
        return { name: 'Full', fill: 1 };
    }
    if (millivolts >= BATTERY_HALF_MV) {
        return { name: 'Half', fill: 0.5 };
    }

    return { name: 'Low', fill: 0.15 };
}

function batteryIcon(fill) {
    const icon = document.createElementNS(SVG_NAMESPACE, 'svg');
    icon.setAttribute('viewBox', '0 0 28 16');
    icon.setAttribute('aria-hidden', 'true');
    icon.classList.add('battery-icon');

    const body = document.createElementNS(SVG_NAMESPACE, 'rect');
    body.setAttribute('x', '1');
    body.setAttribute('y', '1');
    body.setAttribute('width', '23');
    body.setAttribute('height', '14');
    body.setAttribute('rx', '3');
    body.classList.add('battery-body');

    const tip = document.createElementNS(SVG_NAMESPACE, 'rect');
    tip.setAttribute('x', '25');
    tip.setAttribute('y', '5');
    tip.setAttribute('width', '2');
    tip.setAttribute('height', '6');
    tip.setAttribute('rx', '1');
    tip.classList.add('battery-tip');

    const level = document.createElementNS(SVG_NAMESPACE, 'rect');
    level.setAttribute('x', '3');
    level.setAttribute('y', '3');
    level.setAttribute('width', String(19 * fill));
    level.setAttribute('height', '10');
    level.setAttribute('rx', '1.5');
    level.classList.add('battery-level');

    icon.append(body, tip, level);
    return icon;
}

function statTile(label, value, detail) {
    const name = document.createElement('span');
    name.className = 'stat-label';
    name.textContent = label;

    const amount = document.createElement('span');
    amount.className = 'stat-value';
    amount.append(value);

    const tile = document.createElement('div');
    tile.className = 'stat';
    tile.append(name, amount);

    if (detail) {
        const note = document.createElement('span');
        note.className = 'stat-detail';
        note.textContent = detail;
        tile.append(note);
    }

    return tile;
}

function showStatus(info) {
    headerCount.textContent = info.count + ' / ' + info.max;

    const battery = batteryLevel(info.battery_mv);
    const batteryValue = document.createElement('span');
    batteryValue.className = 'battery battery-' + battery.name.toLowerCase();
    batteryValue.append(batteryIcon(battery.fill), battery.name);

    status.replaceChildren(
        statTile('Photos', String(info.count), 'of ' + info.max),
        statTile('Shown this round', String(info.shown), 'new photo ' + describeInterval(info.interval_seconds)),
        statTile('Battery', batteryValue, info.battery_mv + ' mV'),
        statTile('Free on SD card', describeFreeSpace(info.sd_free_bytes), '')
    );

    const hasProblem = info.last_problem !== null;
    problem.hidden = !hasProblem;
    problem.textContent = 'Last problem: ' + info.last_problem;
    infoTab.classList.toggle('alert', hasProblem);
}

// A short message above the tab bar that hides itself.
function showToast(text) {
    toast.textContent = text;
    toast.classList.add('visible');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => toast.classList.remove('visible'), TOAST_MILLISECONDS);
}

async function deletePhoto(id) {
    try {
        const response = await fetch('/api/images/' + id, { method: 'DELETE' });
        const text = await response.text();
        if (response.ok) {
            showToast('Photo deleted');
        } else {
            showToast('Delete failed: ' + text);
        }
    } catch (error) {
        showToast('Delete failed: ' + error.message);
    }

    await load();
}

// The thumbnail is copied from the gallery tile, so opening the sheet makes no request.
function openSheet(item) {
    sheetId = item.dataset.id;
    sheetName.textContent = sheetId;
    sheetCurrent.hidden = !item.classList.contains('current');
    sheetView.href = '/images/' + sheetId + '.bmp';
    sheetActions.hidden = false;
    sheetConfirm.hidden = true;

    const context = sheetPicture.getContext('2d');
    context.clearRect(0, 0, sheetPicture.width, sheetPicture.height);
    const thumbnail = item.querySelector('.thumbnail');
    sheetPicture.classList.toggle('empty', !thumbnail);
    if (thumbnail) {
        context.drawImage(thumbnail, 0, 0, sheetPicture.width, sheetPicture.height);
    }

    sheet.showModal();
}

async function confirmDelete() {
    sheet.close();
    await deletePhoto(sheetId);
}

// The photo on the panel gets a badge in the gallery; its id is in the status.
function markCurrent(id) {
    for (const item of list.children) {
        if (item.dataset.id === id) {
            const badge = document.createElement('span');
            badge.className = 'badge';
            badge.textContent = 'On the frame';
            item.classList.add('current');
            item.querySelector('.tile-picture').append(badge);
        }
    }
}

// Converted photos are named after their upload time (photoId in convert.js), so their ids give
// the time; null for other names. A name that happens to decode to a recent time sorts among them.
function photoTime(id) {
    if (id.length !== TIME_ID_LENGTH) {
        return null;
    }

    const time = parseInt(id, ID_RADIX);
    if (time < EARLIEST_PHOTO_TIME || time > Date.now() + DAY_MILLISECONDS) {
        return null;
    }

    return time;
}

// Newest converted photos first, then the other names in the device's order.
function newestFirst(ids) {
    const timed = ids.filter((id) => photoTime(id) !== null);
    const named = ids.filter((id) => photoTime(id) === null);
    timed.sort((first, second) => photoTime(second) - photoTime(first));

    return timed.concat(named);
}

function showList(ids) {
    message.textContent = ids.length + ' photos';
    list.replaceChildren();

    for (const id of newestFirst(ids)) {
        const placeholder = document.createElement('span');
        placeholder.className = 'thumbnail-placeholder';
        placeholder.textContent = '(no picture)';

        const picture = document.createElement('span');
        picture.className = 'tile-picture';
        picture.append(placeholder);

        const name = document.createElement('span');
        name.className = 'tile-name';
        name.textContent = id;

        const item = document.createElement('li');
        item.className = 'tile';
        item.dataset.id = id;

        const button = document.createElement('button');
        button.className = 'tile-button';
        button.append(picture, name);
        button.addEventListener('click', () => openSheet(item));

        item.append(button);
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
            showStatus(info);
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
    result.className = 'upload-result';
    result.textContent = 'waiting';

    const name = document.createElement('span');
    name.className = 'upload-name';
    name.textContent = label;

    const item = document.createElement('li');
    item.append(name, result, progress);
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

// The tab bar shows one view at a time; the hidden views keep their state.
function showView(viewId) {
    for (const view of document.querySelectorAll('.view')) {
        view.hidden = view.id !== viewId;
    }

    for (const tab of document.querySelectorAll('.tab')) {
        const active = tab.dataset.view === viewId;
        tab.classList.toggle('active', active);
        if (active) {
            tab.setAttribute('aria-current', 'page');
        } else {
            tab.removeAttribute('aria-current');
        }
    }

    window.scrollTo(0, 0);
}

for (const tab of document.querySelectorAll('.tab')) {
    tab.addEventListener('click', () => showView(tab.dataset.view));
}

// Ends the portal so the frame sleeps now. The frame turns Wi-Fi off right after it answers, so a
// lost connection counts as finished too; only an error answer keeps the app open.
async function finishSession() {
    finishButton.disabled = true;
    try {
        const response = await fetch('/api/finish', { method: 'POST' });
        if (!response.ok) {
            showToast('The frame did not finish (' + response.status + ')');
            finishButton.disabled = false;
            return;
        }
    } catch (error) {
        // Expected when Wi-Fi went off before the answer arrived.
    }

    thumbnailGeneration += 1;
    for (const part of document.querySelectorAll('header, main, nav')) {
        part.hidden = true;
    }
    finishedScreen.hidden = false;
}

finishButton.addEventListener('click', finishSession);

document.getElementById('sheet-delete').addEventListener('click', () => {
    sheetActions.hidden = true;
    sheetConfirm.hidden = false;
});
document.getElementById('sheet-cancel').addEventListener('click', () => sheet.close());
document.getElementById('sheet-confirm-delete').addEventListener('click', confirmDelete);
document.getElementById('sheet-close').addEventListener('click', () => sheet.close());

// A tap on the dimmed backdrop lands on the dialog itself and closes the sheet.
sheet.addEventListener('click', (event) => {
    if (event.target === sheet) {
        sheet.close();
    }
});

picker.addEventListener('change', uploadPicked);
load();
