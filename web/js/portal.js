// The portal page's shared parts: the toast, sending a setting to the frame, the tabs and loading
// the page. The other scripts use its functions and state; the time units (MILLISECONDS_PER_SECOND,
// SECONDS_PER_HOUR, DAY_MILLISECONDS and so on) are in local_time.js.

const header = document.querySelector('header');
const toast = document.getElementById('toast');

// The timer that hides the toast.
let toastTimer = null;

// The last status from the frame, so a new interval can be shown without asking for it again.
let frameStatus = null;

// The photo picked to come next (from the status), or null.
let nextId = null;

function getJson(url) {
    return fetch(url).then((response) => {
        if (!response.ok) {
            throw new Error('status ' + response.status);
        }

        return response.json();
    });
}

// Sends a change of a setting to the frame; resolves with true once it is stored. A failure shows
// its toast here, so callers only handle the success.
async function sendSetting(route, request, subject) {
    try {
        const response = await fetch(route, request);
        if (response.ok) {
            return true;
        }

        showToast('The ' + subject + ' could not be changed (' + response.status + ')');
    } catch (error) {
        console.warn('Not saved (' + subject + '):', error);
        showToast('The ' + subject + ' could not be changed');
    }

    return false;
}

const TOAST_MILLISECONDS = 3000;

// Between the colour band and the toast; css/shell.css keeps the same gap at the top of the
// screen.
const TOAST_GAP = 14;

// A short message that hides itself, drawn just below the header or the top of the screen.
function showToast(text) {
    toast.style.setProperty('--toast-top', header.getBoundingClientRect().bottom + TOAST_GAP + 'px');
    toast.textContent = text;
    toast.classList.add('visible');

    clearTimeout(toastTimer);

    toastTimer = setTimeout(() => toast.classList.remove('visible'), TOAST_MILLISECONDS);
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
            statusTiles.textContent = 'Status could not be loaded (' + error.message + ').';
        })
        .then(loadThumbnails);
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

// Runs once every script has loaded, so the scripts may use each other's functions at once.
document.addEventListener('DOMContentLoaded', () => setFrameClock().then(load));
