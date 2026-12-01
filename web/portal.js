const status = document.getElementById('status');
const statusDetails = document.getElementById('status-details');
const intervalButtons = document.querySelectorAll('#interval button');
const quietButtons = document.querySelectorAll('#quiet button');
const quietStart = document.getElementById('quiet-start');
const quietEnd = document.getElementById('quiet-end');
const quietHours = document.getElementById('quiet-hours');
const schedule = document.getElementById('schedule');
const problem = document.getElementById('problem');
const message = document.getElementById('message');
const list = document.getElementById('images');
const sheet = document.getElementById('photo-sheet');
const sheetPicture = document.getElementById('sheet-picture');
const sheetCaption = document.getElementById('sheet-caption');
const sheetCaptionText = document.getElementById('sheet-caption-text');
const sheetCaptionField = document.getElementById('sheet-caption-field');
const sheetCaptionNote = document.getElementById('sheet-caption-note');
const sheetCurrent = document.getElementById('sheet-current');
const sheetAdded = document.getElementById('sheet-added');
const onFrame = document.getElementById('on-frame');
const onFramePicture = document.getElementById('on-frame-picture');
const onFrameName = document.getElementById('on-frame-name');
const onFrameAdded = document.getElementById('on-frame-added');
const sheetActions = document.getElementById('sheet-actions');
const sheetConfirm = document.getElementById('sheet-confirm');
const sheetNext = document.getElementById('sheet-next');
const sheetShowRow = document.getElementById('sheet-show-row');
const sheetShow = document.getElementById('sheet-show');
const sheetShowConfirm = document.getElementById('sheet-show-confirm');
const sheetShowQuestion = document.getElementById('sheet-show-question');
const toast = document.getElementById('toast');
const header = document.querySelector('header');
const sleepSheet = document.getElementById('sleep-sheet');
const sleepText = document.getElementById('sleep-text');
const collectionCount = document.getElementById('collection-count');
const collectionHeading = document.getElementById('collection-heading');
const welcome = document.getElementById('welcome');
const infoTab = document.querySelector('.tab[data-view="view-info"]');
const finishButton = document.getElementById('finish');
const finishedScreen = document.getElementById('finished');
const finishedPicture = document.getElementById('finished-picture');
const finishedTitle = document.getElementById('finished-title');
const finishedText = document.getElementById('finished-text');
const finishedWait = document.getElementById('finished-wait');

// Converted photo ids are 8 base-36 digits; earlier times are not from this portal.
const TIME_ID_LENGTH = 8;
const EARLIEST_PHOTO_TIME = Date.UTC(2024, 0, 1);
const DAY_MILLISECONDS = 24 * 60 * 60 * 1000;
const TOAST_MILLISECONDS = 3000;
// Between the colour band and the toast (portal.css keeps the same gap at the top of the screen).
const TOAST_GAP = 14;
// The exit screen's fade-in (portal.css); the app stays hidden under the paper until then.
const REFRESH_MILLISECONDS = 1000;

// Above this the battery reads Full, below it Half; Low is the frame's own low-battery hold.
const BATTERY_FULL_PERCENT = 70;
const PERCENT_PER_WHOLE = 100;
const MILLIVOLTS_PER_VOLT = 1000;
// The upload bar fills a whole block at a time; portal.css draws it as this many blocks.
const BAR_BLOCKS = 20;
const HOUR_SECONDS = 60 * 60;
const DAY_SECONDS = 24 * HOUR_SECONDS;
const HOURS_PER_DAY = 24;
// The quiet hours the dropdowns offer before any were saved.
const DEFAULT_QUIET_START = 22;
const DEFAULT_QUIET_END = 6;
const MINUTE_SECONDS = 60;
const MILLISECONDS_PER_SECOND = 1000;
// A clock that was off by less than this many units is described in the next smaller unit.
const DRIFT_UNIT_LIMIT = 2;
// The frame's caption limit (max_caption_bytes in caption_text.hpp), counted in UTF-8 bytes; the
// count shows from CAPTION_NOTICE_BYTES on.
const CAPTION_MAX_BYTES = 100;
const CAPTION_NOTICE_BYTES = 80;
// Control characters, line breaks and the Unicode line separators, which the frame rejects.
const CAPTION_BREAKS = /[\u0000-\u001F\u007F-\u009F\u2028\u2029]+/g;

// The device serves one request at a time, so pictures are fetched one after another instead of
// by the browser's parallel image loading. Each entry is { url, resolve }.
const pictureQueue = [];
let pictureQueueRunning = false;

// Previews loaded in this session, by photo id, so a sheet opened again fetches nothing.
const previews = new Map();

// A tile queues its thumbnail once it comes within about one screen above or below the view, so
// it is usually there before it scrolls in, and a long collection costs only what is scrolled to.
const TILE_LOOKAHEAD = '100% 0px';
let tileObserver = null;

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

// The photo the sheet shows, and the timer that hides the toast.
let sheetId = null;
let toastTimer = null;
// Captions loaded in this session, by photo id; an empty string is a photo without one.
const captions = new Map();
// Set by Escape, so leaving the caption field does not save.
let captionEditCancelled = false;
// The last status from the frame, so a new interval can be shown without asking for it again.
let frameStatus = null;
// What setting the frame's clock found, for Details; empty until it answered.
let clockResult = '';
// The photo picked to come next (from the status), or null.
let nextId = null;

// The start of the frame's answer when the photo is stored but its progress is not.
const PHOTO_STORED_ANSWER = 'photo stored';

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

// The frame sends a null percentage without a battery (USB power only), and holds its refreshes
// while the battery is low.
function batteryLevel(percent, hold) {
    if (percent === null) {
        return { name: 'USB', fill: 1, detail: 'no battery' };
    }

    const fill = percent / PERCENT_PER_WHOLE;
    const detail = percent + '%';
    if (hold) {
        return { name: 'Low', fill, detail };
    }
    if (percent >= BATTERY_FULL_PERCENT) {
        return { name: 'Full', fill, detail };
    }

    return { name: 'Half', fill, detail };
}

// A bar under the battery level; red when the battery is low (portal.css).
function batteryMeter(battery) {
    const level = document.createElement('i');
    level.style.width = battery.fill * 100 + '%';

    const meter = document.createElement('span');
    meter.className = 'meter battery-' + battery.name.toLowerCase();
    meter.append(level);
    return meter;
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

function describeCount(count) {
    if (count === 1) {
        return '1 photo';
    }

    return count + ' photos';
}

// The Details facts as [name, value] rows; the clock, the frame time, quiet hours and the network
// only when known.
function describeDetails(info) {
    const rows = [
        ['Battery', (info.battery_mv / MILLIVOLTS_PER_VOLT).toFixed(2) + ' V'],
        ['Card', describeFreeSpace(info.sd_free_bytes) + ' free · ' + info.count + ' of ' + info.max +
            ' photos'],
    ];
    if (clockResult !== '') {
        rows.push(['Clock', clockResult]);
    }
    // UTC like the serial log; 'en-GB' gives 24-hour time whatever the phone's language.
    if (info.rtc_epoch !== null && info.rtc_epoch !== undefined) {
        const time = new Date(info.rtc_epoch * MILLISECONDS_PER_SECOND);
        rows.push(['Frame time', time.toLocaleTimeString('en-GB', { timeZone: 'UTC' }) + ' UTC']);
    }
    if (info.quiet) {
        const quiet = info.quiet;
        rows.push(['Quiet hours', hourText(quiet.start) + '–' + hourText(quiet.end) + ', ' + quiet.rule]);
    }
    let network = location.host;
    if (info.network) {
        network = info.network + ' · ' + location.host;
    }
    rows.push(['Network', network]);

    return rows;
}

function showDetails(info) {
    statusDetails.replaceChildren();
    for (const [name, value] of describeDetails(info)) {
        const term = document.createElement('dt');
        term.textContent = name;
        const detail = document.createElement('dd');
        detail.textContent = value;
        statusDetails.append(term, detail);
    }
}

// "3 s", "5 min" or "4 h": how far the frame's clock was off.
function describeDrift(seconds) {
    if (seconds < DRIFT_UNIT_LIMIT * MINUTE_SECONDS) {
        return seconds + ' s';
    }
    if (seconds < DRIFT_UNIT_LIMIT * HOUR_SECONDS) {
        return Math.round(seconds / MINUTE_SECONDS) + ' min';
    }

    return Math.round(seconds / HOUR_SECONDS) + ' h';
}

// The frame's answer to POST /api/time: whether its clock was set, whether it had lost its time
// (likely a flat coin cell) and how far it was off (the clock minus the phone, so negative is behind).
function describeClock(answer) {
    if (answer.was_lost) {
        return 'Set (had stopped: check the coin cell)';
    }
    if (!answer.was_set) {
        return 'Set (was unset)';
    }
    if (answer.offset_seconds === 0) {
        return 'Set (equal)';
    }

    const drift = describeDrift(Math.abs(answer.offset_seconds));
    if (answer.offset_seconds < 0) {
        return 'Set (' + drift + ' behind)';
    }

    return 'Set (' + drift + ' ahead)';
}

// Sent when the page opens, before the list, so each portal open sets the clock; its drift shows
// in Details once the status is in. A failure leaves the clock as it was.
async function setFrameClock() {
    const seconds = Math.floor(Date.now() / MILLISECONDS_PER_SECOND);
    try {
        const response = await fetch('/api/time', { method: 'POST', body: String(seconds) });
        if (!response.ok) {
            clockResult = 'Not set (' + response.status + ')';
            return;
        }
        clockResult = describeClock(await response.json());
    } catch (error) {
        clockResult = 'Not set (' + error.message + ')';
    }
}

function showStatus(info) {
    frameStatus = info;
    nextId = info.next;
    const battery = batteryLevel(info.battery_percent, info.battery_hold);
    collectionCount.textContent = describeCount(info.count);

    const batteryTile = statTile('Battery', battery.name, battery.detail);
    batteryTile.append(batteryMeter(battery));

    status.replaceChildren(
        batteryTile,
        statTile('This round', info.shown + ' of ' + info.count, 'photos shown')
    );
    showDetails(info);
    markInterval(info.interval_seconds);
    markQuietHours(info.quiet);

    const hasProblem = info.last_problem !== null;
    problem.hidden = !hasProblem;
    problem.textContent = 'Last problem: ' + info.last_problem;
    // A low battery also puts the dot on the Frame tab, now that the header no longer shows it.
    infoTab.classList.toggle('alert', hasProblem || battery.name === 'Low');
}

// Selects the button of the frame's interval; none when the card holds another value.
function markInterval(seconds) {
    for (const button of intervalButtons) {
        button.classList.toggle('selected', Number(button.dataset.seconds) === seconds);
        button.disabled = false;
    }
}

// Saves the picked interval on the frame; the sleep after this portal already uses it. The
// status is not asked for again (counting the free space is slow), only redrawn.
async function setFrameInterval(seconds) {
    for (const button of intervalButtons) {
        button.disabled = true;
    }
    try {
        const response = await fetch('/api/interval', { method: 'POST', body: String(seconds) });
        if (response.ok) {
            frameStatus.interval_seconds = seconds;
            showToast('A new photo ' + describeInterval(seconds));
        } else {
            showToast('The interval could not be changed (' + response.status + ')');
        }
    } catch (error) {
        console.warn('Interval not saved:', error);
        showToast('The interval could not be changed');
    }

    showStatus(frameStatus);
}

// The hours the dropdowns show while quiet hours are off, so turning them on starts from these.
let quietPick = { start: DEFAULT_QUIET_START, end: DEFAULT_QUIET_END };

// "07:00" for an hour.
function hourText(hour) {
    return String(hour).padStart(2, '0') + ':00';
}

// What the interval and quiet hours add up to, like "A new photo every 6 h, none from 22:00 to
// 06:00." The frame counts the interval from its last wake, so no clock times are promised.
function describeSchedule(intervalSeconds, quiet) {
    const every = 'A new photo ' + describeInterval(intervalSeconds);
    if (!quiet) {
        return every + ', day and night.';
    }

    return every + ', none from ' + hourText(quiet.start) + ' to ' + hourText(quiet.end) + '.';
}

// Shows the frame's quiet hours: Off or On, the hours in the dropdowns (hidden while off) and the
// schedule they give with the interval.
function markQuietHours(quiet) {
    if (quiet) {
        quietPick = { start: quiet.start, end: quiet.end };
    }

    for (const button of quietButtons) {
        button.classList.toggle('selected', (button.dataset.on === 'yes') === Boolean(quiet));
        button.disabled = false;
    }

    quietStart.value = quietPick.start;
    quietEnd.value = quietPick.end;
    quietStart.disabled = false;
    quietEnd.disabled = false;
    quietHours.hidden = !quiet;
    schedule.textContent = describeSchedule(frameStatus.interval_seconds, quiet);
}

// Saves quiet hours with this phone's time-zone rule (local_time.js), so the frame can tell its
// UTC clock's local hour, or turns them off (null). The sleep after this portal already uses them.
async function setQuietHours(hours) {
    for (const control of [...quietButtons, quietStart, quietEnd]) {
        control.disabled = true;
    }

    let body = 'off';
    let quiet = null;
    if (hours) {
        const rule = phoneTimeZoneRule();
        body = hours.start + ' ' + hours.end + ' ' + rule;
        quiet = { start: hours.start, end: hours.end, rule };
    }

    try {
        const response = await fetch('/api/quiet', { method: 'POST', body });
        if (response.ok) {
            frameStatus.quiet = quiet;
            showToast(describeQuietHours(quiet));
        } else {
            showToast('The quiet hours could not be changed (' + response.status + ')');
        }
    } catch (error) {
        console.warn('Quiet hours not saved:', error);
        showToast('The quiet hours could not be changed');
    }

    showStatus(frameStatus);
}

// A new hour in a dropdown saves at once; equal hours would mean none, so they are refused.
function pickQuietHours() {
    const hours = { start: Number(quietStart.value), end: Number(quietEnd.value) };
    if (hours.start === hours.end) {
        showToast('Pick two different hours');
        showStatus(frameStatus);
        return;
    }

    setQuietHours(hours);
}

function describeQuietHours(quiet) {
    if (!quiet) {
        return 'Quiet hours off';
    }

    return 'No new photos from ' + hourText(quiet.start) + ' until ' + hourText(quiet.end);
}

// A short message that hides itself, drawn just below the header or the top of the screen.
function showToast(text) {
    toast.style.setProperty('--toast-top', header.getBoundingClientRect().bottom + TOAST_GAP + 'px');
    toast.textContent = text;
    toast.classList.add('visible');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => toast.classList.remove('visible'), TOAST_MILLISECONDS);
}

// The caption as the frame accepts it: one line without spaces at either end.
function cleanCaption(text) {
    return text.replace(CAPTION_BREAKS, ' ').trim();
}

function captionBytes(text) {
    return new TextEncoder().encode(text).length;
}

// "86 / 100" near the limit, red past it; empty otherwise.
function showCaptionCount(note, text) {
    const bytes = captionBytes(text);
    note.classList.toggle('over', bytes > CAPTION_MAX_BYTES);
    if (bytes < CAPTION_NOTICE_BYTES) {
        note.textContent = '';
        return;
    }
    note.textContent = bytes + ' / ' + CAPTION_MAX_BYTES;
}

// Resolves once the caption is in `captions` ("" when it has none); rejects when it could not be
// loaded. Asked once per session.
async function loadCaption(id) {
    if (captions.has(id)) {
        return;
    }

    const response = await fetch('/captions/' + id + '.txt');
    if (response.status === 404) {
        captions.set(id, '');
        return;
    }
    if (!response.ok) {
        throw new Error('status ' + response.status);
    }
    captions.set(id, await response.text());
}

// Saves a cleaned caption, or removes it when empty; resolves with an error text, or null when
// the frame stored it.
async function saveCaption(id, caption) {
    try {
        const response = await fetch('/api/captions/' + id, { method: 'POST', body: caption });
        if (!response.ok) {
            return response.status + ': ' + (await response.text());
        }
    } catch (error) {
        return error.message;
    }

    captions.set(id, caption);
    if (id === onFrame.dataset.id) {
        showFrameName(id);
    }
    return null;
}

// "Added 14 November", or the name when it gives no date (photos not added by this portal).
function describeAddedOrName(id) {
    const added = describeAdded(id);
    if (added === '') {
        return id;
    }
    return added;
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

// Draws a gallery thumbnail into a larger picture; without one the canvas shows its placeholder.
function drawPicture(canvas, thumbnail) {
    const context = canvas.getContext('2d');
    context.clearRect(0, 0, canvas.width, canvas.height);
    canvas.classList.toggle('empty', !thumbnail);
    if (thumbnail) {
        context.drawImage(thumbnail, 0, 0, canvas.width, canvas.height);
    }
}

// "Added 14 November" for converted photos (the year only when it is not this year); empty for
// other names.
function describeAdded(id) {
    const time = photoTime(id);
    if (time === null) {
        return '';
    }

    const date = new Date(time);
    const options = { day: 'numeric', month: 'long' };
    if (date.getFullYear() !== new Date().getFullYear()) {
        options.year = 'numeric';
    }

    return 'Added ' + date.toLocaleDateString('en-GB', options);
}

// Resolves with the photo's preview, or null when it has none. Kept for the session, except a
// missing one, which may be uploaded meanwhile.
async function loadPreview(id) {
    if (!previews.has(id)) {
        const image = await queuePicture('/previews/' + id + '.png', { first: true });
        if (!image) {
            return null;
        }
        previews.set(id, image);
    }

    return previews.get(id);
}

// Draws the preview over the thumbnail, if the sheet still shows that photo.
async function showPreview(id) {
    const preview = await loadPreview(id);
    if (preview && sheet.open && sheetId === id) {
        drawPicture(sheetPicture, preview);
    }
}

// The picture above the gallery is drawn from the preview, which is sharp at that size; without
// one, the thumbnail fills in (showThumbnail).
async function showFramePreview(id) {
    const preview = await loadPreview(id);
    if (preview && !onFrame.hidden && onFrame.dataset.id === id) {
        drawPicture(onFramePicture, preview);
    }
}

// The thumbnail is copied from the gallery tile at once; the preview follows (showPreview).
function openSheet(item) {
    sheetId = item.dataset.id;
    sheetAdded.textContent = describeAddedOrName(sheetId);
    showSheetCaption(sheetId);
    const isCurrent = item.classList.contains('current');
    const isNext = sheetId === nextId;
    // "Photo 3 of 12", with the photo's state when it has one.
    const position = Array.from(list.children).indexOf(item) + 1;
    let kicker = 'Photo ' + position + ' of ' + list.children.length;
    if (isCurrent) {
        kicker += ' · On the frame now';
    } else if (isNext) {
        kicker += ' · Shows next';
    }
    sheetCurrent.textContent = kicker;
    // The photo on the frame needs no pick and showing it again would only redraw it; a picked
    // one offers to undo the pick.
    sheetShowRow.hidden = isCurrent;
    sheetNext.disabled = false;
    if (isNext) {
        sheetNext.textContent = "Don't show next";
    } else {
        sheetNext.textContent = 'Show next';
    }
    sheetActions.hidden = false;
    sheetConfirm.hidden = true;
    sheetShowConfirm.hidden = true;
    drawPicture(sheetPicture, item.querySelector('.thumbnail'));

    sheet.showModal();
    showPreview(sheetId);
}

// Picks the sheet's photo to come next, or undoes that pick. The sheet closes first, because the
// toast is drawn under the open dialog.
async function toggleNext() {
    const id = sheetId;
    const picking = id !== nextId;

    sheetNext.disabled = true;
    sheet.close();

    try {
        let response;
        if (picking) {
            response = await fetch('/api/next', { method: 'POST', body: id });
        } else {
            response = await fetch('/api/next', { method: 'DELETE' });
        }
        if (!response.ok) {
            showToast('The next photo could not be changed (' + response.status + ')');
            return;
        }
    } catch (error) {
        console.warn('Show next not changed:', error);
        showToast('The next photo could not be changed');
        return;
    }

    if (picking) {
        nextId = id;
        showToast("Shows next: press the frame's button or wait for the timer");
    } else {
        nextId = null;
        showToast('Back to the shuffle');
    }

    // Without a status the page never loaded one, but the pick itself still went through.
    if (frameStatus) {
        frameStatus.next = nextId;
    }
    
    markNext();
}

// Show now ends the portal, so it asks first; it also says when it replaces another photo's pick.
function askShowNow() {
    let question = 'Show it now? The frame changes in about 30 seconds and this page closes.';
    if (nextId !== null && nextId !== sheetId) {
        question += ' It replaces the photo picked to show next.';
    }
    sheetShowQuestion.textContent = question;
    sheetActions.hidden = true;
    sheetShowConfirm.hidden = false;
}

// The frame saves the photo as the next pick and ends the session, then shows it before it
// sleeps. A lost connection counts as done, as after Done.
async function showNow() {
    const id = sheetId;
    sheetShowConfirm.hidden = true;
    try {
        const response = await fetch('/api/show', { method: 'POST', body: id });
        if (!response.ok) {
            sheetActions.hidden = false;
            showToast('The photo could not be shown (' + response.status + ')');
            return;
        }
    } catch (error) {
        // Expected when Wi-Fi went off before the answer arrived.
    }

    sheet.close();
    finishedPicture.hidden = false;
    finishedWait.hidden = false;
    showFinishedScreen(
        sheetPicture,
        'Changing to this photo',
        'About 30 seconds, then the frame sleeps. Hold its button for 3 seconds to come back here.'
    );
}

// The caption line: the caption with its pencil, or "Add a caption". Hidden until the caption is
// loaded, so an existing one is never shown as missing and overwritten.
async function showSheetCaption(id) {
    sheetCaption.hidden = true;
    sheetCaptionField.hidden = true;
    sheetCaptionNote.textContent = '';
    sheetCaptionNote.classList.remove('over');
    try {
        await loadCaption(id);
    } catch (error) {
        if (sheetId === id) {
            sheetCaptionNote.textContent = 'Caption could not be loaded';
        }
        return;
    }
    if (sheetId !== id) {
        return;
    }

    const caption = captions.get(id);
    sheetCaption.classList.toggle('empty', caption === '');
    if (caption === '') {
        sheetCaptionText.textContent = 'Add a caption';
    } else {
        sheetCaptionText.textContent = caption;
    }
    sheetCaption.hidden = false;
}

// The field is as tall as its text, so a long caption takes a second line. Set here because
// Safari does not support CSS field-sizing.
function fitCaptionField() {
    sheetCaptionField.style.height = 'auto';
    sheetCaptionField.style.height = sheetCaptionField.scrollHeight + 'px';
}

function startCaptionEdit() {
    captionEditCancelled = false;
    sheetCaptionField.value = captions.get(sheetId);
    sheetCaption.hidden = true;
    sheetCaptionField.hidden = false;
    fitCaptionField();
    showCaptionCount(sheetCaptionNote, sheetCaptionField.value);
    sheetCaptionField.focus();
    sheetCaptionField.select();
}

// Leaving the field saves, unless Escape cancelled or nothing changed. Also runs when the sheet
// closes while editing.
async function finishCaptionEdit() {
    const id = sheetId;
    const caption = cleanCaption(sheetCaptionField.value);
    const unchanged = caption === captions.get(id);

    if (captionEditCancelled || unchanged) {
        showSheetCaption(id);
        return;
    }
    if (captionBytes(caption) > CAPTION_MAX_BYTES) {
        await showSheetCaption(id);
        sheetCaptionNote.textContent = 'Not saved: too long';
        return;
    }

    sheetCaptionField.hidden = true;
    sheetCaptionNote.textContent = 'Saving…';
    const problem = await saveCaption(id, caption);
    await showSheetCaption(id);
    if (problem && sheetId === id) {
        sheetCaptionNote.textContent = 'Not saved (' + problem + ')';
    }
}

async function confirmDelete() {
    sheet.close();
    await deletePhoto(sheetId);
}

// Outlines the Show next pick with a dashed line; none when nothing is picked.
function markNext() {
    for (const item of list.children) {
        item.classList.toggle('next', item.dataset.id === nextId);
    }
}

// Outlines the photo on the panel (its id is in the status) and shows it above the gallery;
// hidden when it is not in the list. Its preview is queued before the gallery's thumbnails.
function markCurrent(id) {
    onFrame.hidden = true;
    for (const item of list.children) {
        if (item.dataset.id === id) {
            item.classList.add('current');
            onFrame.dataset.id = id;
            showFrameName(id);
            showFrameCaption(id);
            drawPicture(onFramePicture, item.querySelector('.thumbnail'));
            onFrame.hidden = false;
            showFramePreview(id);
        }
    }
}

// The hero's lines: with a caption, the caption and then "Added …" (or the name when it gives no
// date); without one, the name and then "Added …".
function showFrameName(id) {
    const caption = captions.get(id);
    const hasCaption = caption !== undefined && caption !== '';
    onFrameName.classList.toggle('caption-line', hasCaption);
    if (hasCaption) {
        onFrameName.textContent = caption;
        onFrameAdded.textContent = describeAddedOrName(id);
    } else {
        onFrameName.textContent = id;
        onFrameAdded.textContent = describeAdded(id);
    }
}

// One small request after the status; a caption that cannot be loaded leaves the name.
async function showFrameCaption(id) {
    try {
        await loadCaption(id);
    } catch (error) {
        console.warn('Caption of the photo on the frame not loaded:', error);
        return;
    }
    if (onFrame.dataset.id === id) {
        showFrameName(id);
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
    // The count is in the heading; an empty collection gets the welcome instead of a heading.
    const empty = ids.length === 0;
    message.hidden = true;
    welcome.hidden = !empty;
    collectionHeading.hidden = empty;
    list.replaceChildren();

    for (const id of newestFirst(ids)) {
        const placeholder = document.createElement('span');
        placeholder.className = 'thumbnail-placeholder';
        placeholder.textContent = '(no picture)';

        const picture = document.createElement('span');
        picture.className = 'tile-picture';
        picture.append(placeholder);

        const item = document.createElement('li');
        item.className = 'tile';
        item.dataset.id = id;

        const button = document.createElement('button');
        button.className = 'tile-button';
        button.setAttribute('aria-label', id);
        button.append(picture);
        button.addEventListener('click', () => openSheet(item));

        item.append(button);
        list.appendChild(item);
    }
}

// Resolves with the loaded image, or null when the device has no such picture.
function fetchPicture(url) {
    return new Promise((resolve) => {
        const image = new Image();
        image.addEventListener('load', () => resolve(image));
        image.addEventListener('error', () => resolve(null));
        image.src = url;
    });
}

// Resolves like fetchPicture once the picture's turn came; `first` puts it before the waiting
// ones (a sheet's preview before gallery thumbnails).
function queuePicture(url, { first }) {
    return new Promise((resolve) => {
        if (first) {
            pictureQueue.unshift({ url, resolve });
        } else {
            pictureQueue.push({ url, resolve });
        }
        runPictureQueue();
    });
}

async function runPictureQueue() {
    if (pictureQueueRunning) {
        return;
    }

    pictureQueueRunning = true;
    while (pictureQueue.length > 0) {
        const entry = pictureQueue.shift();
        entry.resolve(await fetchPicture(entry.url));
    }
    pictureQueueRunning = false;
}

// Drops the waiting pictures (they resolve with null) and stops an older list's tiles from
// queueing more.
function clearPictureQueue() {
    if (tileObserver) {
        tileObserver.disconnect();
        tileObserver = null;
    }
    for (const entry of pictureQueue.splice(0)) {
        entry.resolve(null);
    }
}

function showThumbnail(item, image) {
    const placeholder = item.querySelector('.thumbnail-placeholder');
    if (!image || !placeholder) {
        return;
    }

    image.className = 'thumbnail';
    image.alt = '';
    placeholder.replaceWith(image);
    // Only while the preview has not drawn it, for photos without one.
    if (item.classList.contains('current') && onFramePicture.classList.contains('empty')) {
        drawPicture(onFramePicture, image);
    }
}

function queueThumbnail(item) {
    queuePicture('/thumbs/' + item.dataset.id + '.jpg', { first: false }).then((image) =>
        showThumbnail(item, image),
    );
}

// The photo on the frame's thumbnail is queued at once, after its preview (markCurrent), in case
// it has no preview; the other tiles queue theirs as they come near the view (TILE_LOOKAHEAD).
function loadThumbnails() {
    tileObserver = new IntersectionObserver(
        (entries, observer) => {
            for (const entry of entries) {
                if (entry.isIntersecting) {
                    observer.unobserve(entry.target);
                    queueThumbnail(entry.target);
                }
            }
        },
        { rootMargin: TILE_LOOKAHEAD },
    );

    for (const item of list.children) {
        if (item.classList.contains('current')) {
            queueThumbnail(item);
        } else {
            tileObserver.observe(item);
        }
    }
}

// The device serves one request at a time, so the status is asked for after the list and the
// thumbnails after the status.
function load() {
    clearPictureQueue();

    return getJson('/api/images')
        .then(showList)
        .catch((error) => {
            message.textContent = 'Photos could not be loaded (' + error.message + ').';
            message.hidden = false;
        })
        .then(() => getJson('/api/status'))
        .then((info) => {
            showStatus(info);
            markCurrent(info.current);
            markNext();
        })
        .catch((error) => {
            status.textContent = 'Status could not be loaded (' + error.message + ').';
        })
        .then(loadThumbnails);
}

// XMLHttpRequest instead of fetch because only it reports upload progress. Resolves with true
// when the device stored the photo.
function uploadFile(file, progress, result) {
    return new Promise((resolve) => {
        const request = new XMLHttpRequest();
        request.open('POST', '/api/images');

        request.upload.addEventListener('progress', (event) => {
            if (event.lengthComputable) {
                progress.value = Math.floor((event.loaded / event.total) * BAR_BLOCKS) / BAR_BLOCKS;
                result.textContent = 'Adding… ' + Math.round(progress.value * 100) + '%';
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

// Halves the dithered pixels to the thumbnail JPEG; null when the browser could not encode it.
function makeThumbnail(pixels) {
    const half = averageHalf(pixels.data, pixels.width, pixels.height);
    const canvas = document.createElement('canvas');
    canvas.width = THUMBNAIL_WIDTH;
    canvas.height = THUMBNAIL_HEIGHT;
    const thumbnailPixels = new ImageData(half, THUMBNAIL_WIDTH, THUMBNAIL_HEIGHT);
    canvas.getContext('2d').putImageData(thumbnailPixels, 0, 0);

    return new Promise((resolve) => canvas.toBlob(resolve, THUMBNAIL_TYPE, THUMBNAIL_QUALITY));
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
    // Closed first, because the toast and the exit screen are drawn under an open dialog.
    sleepSheet.close();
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

    // The photo on the frame, copied from the top of the gallery; left out when there is none.
    finishedPicture.hidden = onFrame.hidden;
    finishedWait.hidden = true;
    let title = 'Sleeping now';
    const next = describeNextPhoto();
    if (next !== '') {
        title = 'Next photo ' + next;
    }
    showFinishedScreen(onFramePicture, title, "Hold the frame's button for 3 seconds to come back here.");
}

function isQuietSecond(secondOfDay, quiet) {
    const start = quiet.start * HOUR_SECONDS;
    const end = quiet.end * HOUR_SECONDS;
    if (start <= end) {
        return secondOfDay >= start && secondOfDay < end;
    }

    return secondOfDay >= start || secondOfDay < end;
}

// How long the frame sleeps once this page closes at `now`: one interval, stretched to the end of
// the quiet hours when it would wake inside them, as quiet_sleep_seconds (quiet_hours.cpp) does.
// The phone's time stands in for the frame's clock, which this page set when it opened.
function sleepAfterPortalSeconds(now, intervalSeconds, quiet) {
    if (!quiet) {
        return intervalSeconds;
    }

    const secondOfDay =
        now.getHours() * HOUR_SECONDS + now.getMinutes() * MINUTE_SECONDS + now.getSeconds();
    const wake = (secondOfDay + intervalSeconds) % DAY_SECONDS;
    if (!isQuietSecond(wake, quiet)) {
        return intervalSeconds;
    }

    return intervalSeconds + ((quiet.end * HOUR_SECONDS + DAY_SECONDS - wake) % DAY_SECONDS);
}

// Whole calendar days from one local date to another; going through UTC keeps a daylight-saving
// change from making a day 23 or 25 hours long.
function calendarDaysBetween(from, to) {
    const fromDay = Date.UTC(from.getFullYear(), from.getMonth(), from.getDate());
    const toDay = Date.UTC(to.getFullYear(), to.getMonth(), to.getDate());
    return Math.round((toDay - fromDay) / (DAY_SECONDS * MILLISECONDS_PER_SECOND));
}

// When the next photo comes if this page closes now: "in about 6 hours", or the end of the quiet
// hours as a clock time ("tomorrow at 06:00"); empty before the status is in.
function describeNextPhoto() {
    if (!frameStatus) {
        return '';
    }

    const now = new Date();
    const seconds = sleepAfterPortalSeconds(now, frameStatus.interval_seconds, frameStatus.quiet);
    if (seconds !== frameStatus.interval_seconds) {
        const wake = new Date(now.getTime() + seconds * MILLISECONDS_PER_SECOND);
        const clock = hourText(wake.getHours());
        const days = calendarDaysBetween(now, wake);
        if (days === 0) {
            return 'at ' + clock;
        }
        if (days === 1) {
            return 'tomorrow at ' + clock;
        }
        return 'on ' + wake.toLocaleDateString('en-GB', { weekday: 'long' }) + ' at ' + clock;
    }

    const hours = Math.round(seconds / HOUR_SECONDS);
    if (hours === 1) {
        return 'in about 1 hour';
    }
    return 'in about ' + hours + ' hours';
}

// Says which photo stays on the frame (its caption when it has one) and when the next one comes.
function openSleepSheet() {
    const caption = captions.get(onFrame.dataset.id);
    let text = 'It keeps showing the photo it shows now.';
    if (!onFrame.hidden && caption) {
        text = 'It keeps showing “' + caption + '”.';
    }
    const next = describeNextPhoto();
    if (next !== '') {
        text += ' The next photo comes ' + next + '.';
    }
    sleepText.textContent = text;
    finishButton.disabled = false;
    sleepSheet.showModal();
}

// The last screen once the session has ended, with a copy of the picture the frame shows.
function showFinishedScreen(picture, title, text) {
    clearPictureQueue();

    if (picture.classList.contains('empty')) {
        drawPicture(finishedPicture, null);
    } else {
        drawPicture(finishedPicture, picture);
    }
    finishedTitle.textContent = title;
    finishedText.textContent = text;
    finishedScreen.hidden = false;

    setTimeout(() => {
        for (const part of document.querySelectorAll('header, main, nav')) {
            part.hidden = true;
        }
    }, REFRESH_MILLISECONDS);
}

finishButton.addEventListener('click', finishSession);
document.getElementById('sleep-open').addEventListener('click', openSleepSheet);
document.getElementById('sleep-cancel').addEventListener('click', () => sleepSheet.close());
sleepSheet.addEventListener('click', (event) => {
    if (event.target === sleepSheet) {
        sleepSheet.close();
    }
});

for (const button of intervalButtons) {
    button.addEventListener('click', () => setFrameInterval(Number(button.dataset.seconds)));
}

for (let hour = 0; hour < HOURS_PER_DAY; ++hour) {
    quietStart.add(new Option(hourText(hour), hour));
    quietEnd.add(new Option(hourText(hour), hour));
}

for (const button of quietButtons) {
    button.addEventListener('click', () => {
        if (button.dataset.on === 'yes') {
            setQuietHours(quietPick);
        } else {
            setQuietHours(null);
        }
    });
}

quietStart.addEventListener('change', pickQuietHours);
quietEnd.addEventListener('change', pickQuietHours);

sheetNext.addEventListener('click', toggleNext);
document.getElementById('welcome-add').addEventListener('click', () => showView('view-add'));
sheetCaption.addEventListener('click', startCaptionEdit);
sheetCaptionField.addEventListener('input', () => {
    fitCaptionField();
    showCaptionCount(sheetCaptionNote, cleanCaption(sheetCaptionField.value));
});
// Enter saves (a caption is one line); Escape cancels without also closing the sheet.
sheetCaptionField.addEventListener('keydown', (event) => {
    if (event.key === 'Enter') {
        event.preventDefault();
        sheetCaptionField.blur();
    }
    if (event.key === 'Escape') {
        event.preventDefault();
        captionEditCancelled = true;
        sheetCaptionField.blur();
    }
});
sheetCaptionField.addEventListener('blur', finishCaptionEdit);
document.getElementById('sheet-delete').addEventListener('click', () => {
    sheetActions.hidden = true;
    sheetConfirm.hidden = false;
});
document.getElementById('sheet-cancel').addEventListener('click', () => sheet.close());
sheetShow.addEventListener('click', askShowNow);
document.getElementById('sheet-show-go').addEventListener('click', showNow);
document.getElementById('sheet-show-cancel').addEventListener('click', () => {
    sheetShowConfirm.hidden = true;
    sheetActions.hidden = false;
});
document.getElementById('sheet-confirm-delete').addEventListener('click', confirmDelete);
document.getElementById('sheet-close').addEventListener('click', () => sheet.close());

// A tap on the dimmed backdrop lands on the dialog itself and closes the sheet.
sheet.addEventListener('click', (event) => {
    if (event.target === sheet) {
        sheet.close();
    }
});

setFrameClock().then(load);
