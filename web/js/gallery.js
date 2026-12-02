// The Photos tab: the photo on the frame, the collection, and loading the pictures one at a time.

const message = document.getElementById('message');
const list = document.getElementById('images');
const collectionCount = document.getElementById('collection-count');
const collectionHeading = document.getElementById('collection-heading');
const welcome = document.getElementById('welcome');
const onFrame = document.getElementById('on-frame');
const onFramePicture = document.getElementById('on-frame-picture');
const onFrameName = document.getElementById('on-frame-name');
const onFrameAdded = document.getElementById('on-frame-added');

// Converted photo ids are 8 base-36 digits; earlier times are not from this portal.
const TIME_ID_LENGTH = 8;

const EARLIEST_PHOTO_TIME = Date.UTC(2024, 0, 1);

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

// "Added 14 November", or the name when it gives no date (photos not added by this portal).
function describeAddedOrName(id) {
    const added = describeAdded(id);
    if (added === '') {
        return id;
    }

    return added;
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

// Outlines the Show next pick with a dashed line; none when nothing is picked.
function markNext() {
    for (const item of list.children) {
        item.classList.toggle('next', item.dataset.id === nextId);
    }
}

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

// Draws a gallery thumbnail into a larger picture; without one the canvas shows its placeholder.
function drawPicture(canvas, thumbnail) {
    const context = canvas.getContext('2d');
    context.clearRect(0, 0, canvas.width, canvas.height);

    canvas.classList.toggle('empty', !thumbnail);
    if (thumbnail) {
        context.drawImage(thumbnail, 0, 0, canvas.width, canvas.height);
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

    showFrameNameIfCurrent(id);
}

// Redraws the hero's lines when `id` is the photo it shows.
function showFrameNameIfCurrent(id) {
    if (onFrame.dataset.id === id) {
        showFrameName(id);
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

document.getElementById('welcome-add').addEventListener('click', () => showView('view-add'));
